#include "poller.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_heap_caps.h>
#include <freertos/task.h>

#include "miniz.h"   // the inflater in the chip's ROM

#include "board_config.h"
#include "core/feed_parse.h"
#include "net.h"
#include "patient_client.h"
#include "psram_alloc.h"
#include "settings.h"
#include "updater.h"

extern "C" const uint8_t rootca_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
extern "C" const uint8_t rootca_crt_bundle_end[] asm("_binary_x509_crt_bundle_end");

namespace {

// Both feeds ask for a client that says what it is and where to find its owner.
constexpr const char* USER_AGENT =
    "SkyRadar/" PUCK_FW_VERSION " (ESP32-P4 panel; +https://github.com/markab/SkyRadar)";
constexpr uint16_t CONNECT_TIMEOUT_MS = 5000;
constexpr uint16_t TOTAL_TIMEOUT_MS = 12000;
// A 250 nm circle over busy airspace measured 281 KB. Twice that, in PSRAM.
constexpr size_t BODY_MAX = 600 * 1024;
// adsb.fi allows one request a second; never ask faster, whatever woke the task.
constexpr uint32_t MIN_GAP_MS = 1200;
// Below this, in one piece, a secure connection cannot be opened (the same
// line main.cpp restarts at when it lasts).
constexpr size_t LOW_MEMORY_BLOCK = 40 * 1024;
// The TLS client lives on this stack.
constexpr uint32_t TASK_STACK = 16384;
constexpr UBaseType_t TASK_PRIORITY = 2;
constexpr BaseType_t TASK_CORE = 0;

SemaphoreHandle_t s_lock = nullptr;
TaskHandle_t s_task = nullptr;
char* s_body = nullptr;
// A reply as it arrived, when it arrived compressed.
constexpr size_t PACKED_MAX = 256 * 1024;
char* s_packed = nullptr;
tinfl_decompressor* s_inflater = nullptr;
uint32_t s_retry_after_s = 0;   // from the last reply, when it was a 429
size_t s_last_packed = 0;   // how many bytes the last reply was on the wire, if compressed

// Shared with the UI thread, under s_lock.
std::vector<AircraftFix> s_fixes;
bool s_fixes_new = false;
PollStatus s_status;
bool s_wake = false;
bool s_paused = false;
struct LookupRequest {
  bool pending = false;
  uint32_t hex = 0;
  char flight[12] = "";
} s_lookup_request;
struct LookupAnswer {
  bool ready = false;
  uint32_t hex = 0;
  LookupInfo info;
} s_lookup_answer;
// The flight being followed. `query` is what to search for; once found, `hex`
// is what to ask after.
struct FollowTask {
  bool on = false;
  bool searching = false;
  uint32_t known_hex = 0;   // set when following starts with an aircraft already known
  char query[12] = "";
} s_follow;
std::vector<FollowReport> s_follow_reports;
struct PhotoRequest {
  bool pending = false;
  uint32_t hex = 0;
  int box_w = 0, box_h = 0;
} s_photo_request;
struct RainRequest {
  bool pending = false;
  RainPlan plan;
} s_rain_request;
struct RainAnswer {
  bool ready = false;
  RainMap map;
} s_rain_answer;
struct PhotoAnswer {
  bool ready = false;
  uint32_t hex = 0;
  PhotoImage image;
} s_photo_answer;

// Collects a response body into s_body. writeToStream() rather than
// getString(), so the body goes to PSRAM and a chunked reply is decoded.
class BodyWriter : public Stream {
 public:
  size_t length = 0;
  bool overflowed = false;

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t* data, size_t size) override {
    if (length + size >= limit) {
      overflowed = true;
      return 0;
    }
    memcpy(into + length, data, size);
    length += size;
    into[length] = '\0';
    return size;
  }
  char* into = s_body;
  size_t limit = BODY_MAX;
};

// Unpacks a gzip reply from s_packed into s_body. Returns the length, or 0.
// The feeds compress about four to one, and the size of a reply matters here
// beyond the time it takes: what arrives waits in internal RAM until it is
// read, and a 150 KB burst was more than there is (the panel restarted at
// 100 nm). The checksum at the end is not checked: TLS has already vouched for
// every byte.
size_t gunzip(size_t packed) {
  const uint8_t* in = reinterpret_cast<const uint8_t*>(s_packed);
  if (s_inflater == nullptr || packed < 18 || in[0] != 0x1F || in[1] != 0x8B || in[2] != 8) return 0;
  const uint8_t flags = in[3];
  size_t at = 10;
  if (flags & 0x04) {                       // extra field
    if (at + 2 > packed) return 0;
    at += 2 + (in[at] | (in[at + 1] << 8));
  }
  for (uint8_t bit : {0x08, 0x10}) {        // file name, comment
    if (flags & bit) {
      while (at < packed && in[at] != 0) ++at;
      ++at;
    }
  }
  if (flags & 0x02) at += 2;                // header checksum
  if (at >= packed) return 0;
  size_t in_size = packed - at;
  size_t out_size = BODY_MAX - 1;
  tinfl_init(s_inflater);
  const tinfl_status status =
      tinfl_decompress(s_inflater, in + at, &in_size, reinterpret_cast<uint8_t*>(s_body),
                       reinterpret_cast<uint8_t*>(s_body), &out_size,
                       TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  if (status != TINFL_STATUS_DONE) return 0;
  s_body[out_size] = '\0';
  return out_size;
}

// What each kind of network job has kept of internal RAM since start-up: the
// free internal RAM before the job less after it, summed. A job that leaks, or
// leaves its pieces scattered, climbs steadily; the rest hover near nothing.
// Other tasks allocate meanwhile, so small numbers are noise.
int32_t s_job_kept[static_cast<int>(NetJob::Count)] = {};
volatile NetJob s_job_running = NetJob::Count;

struct JobMeter {
  NetJob job;
  size_t before;
  explicit JobMeter(NetJob j) : job(j), before(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)) {
    s_job_running = j;
  }
  ~JobMeter() {
    const size_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    s_job_kept[static_cast<int>(job)] += static_cast<int32_t>(before) - static_cast<int32_t>(after);
    s_job_running = NetJob::Count;
  }
};

// GET an https address. Returns the HTTP status, or a negative HTTPClient code
// when there was no answer. On 200 the body is in s_body, `*length` long.
int http_get(const char* url, size_t* length) {
  *length = 0;
  // adsb.fi allows one request a second and counts refusals against the
  // asker; adsb.lol is treated alike. Readings, searches and the refresh of a
  // followed flight all come through here, so the gap is kept here, from the
  // end of one request to the start of the next, whichever of them it was.
  const bool feed = strstr(url, "adsb.fi/") != nullptr || strstr(url, "adsb.lol/") != nullptr;
  static uint32_t last_feed_ms = 0;
  if (feed && last_feed_ms != 0) {
    const uint32_t since = millis() - last_feed_ms;
    if (since < MIN_GAP_MS) vTaskDelay(pdMS_TO_TICKS(MIN_GAP_MS - since));
  }
  struct Stamp {
    bool on;
    uint32_t* at;
    ~Stamp() { if (on) *at = millis() | 1u; }
  } stamp{feed, &last_feed_ms};
  // The owner's own receiver speaks plain http on the home network; everything
  // else is https.
  const bool secure = strncmp(url, "http://", 7) != 0;
  Patient<WiFiClient> plain;
  Patient<WiFiClientSecure> tls;
  plain.quiet_ms = tls.quiet_ms = TOTAL_TIMEOUT_MS;
  if (secure) {
    // Validated against the built-in roots, never setInsecure().
    tls.setCACertBundle(rootca_crt_bundle_start,
                        static_cast<size_t>(rootca_crt_bundle_end - rootca_crt_bundle_start));
  }
  HTTPClient http;
  http.setConnectTimeout(CONNECT_TIMEOUT_MS);
  http.setTimeout(TOTAL_TIMEOUT_MS);
  http.setUserAgent(USER_AGENT);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!(secure ? http.begin(tls, url) : http.begin(plain, url))) {
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  http.addHeader("Accept", "application/json");
  // Compressed if the server will: see gunzip().
  const bool may_pack = s_packed != nullptr && s_inflater != nullptr;
  if (may_pack) http.setAcceptEncoding("gzip");
  static const char* kept[] = {"Content-Encoding", "Retry-After"};
  http.collectHeaders(kept, 2);
  int status = http.GET();
  // Seconds, when a feed says how long to stay away (a date reads as 0).
  s_retry_after_s = status == 429 ? static_cast<uint32_t>(http.header("Retry-After").toInt()) : 0;
  if (status == HTTP_CODE_OK) {
    const bool packed = may_pack && http.header("Content-Encoding").equalsIgnoreCase("gzip");
    BodyWriter writer;
    if (packed) {
      writer.into = s_packed;
      writer.limit = PACKED_MAX;
    }
    const int written = http.writeToStream(&writer);
    if (writer.overflowed) {
      status = HTTPC_ERROR_TOO_LESS_RAM;
    } else if (written < 0) {
      status = written;
    } else if (packed) {
      *length = gunzip(writer.length);
      if (*length == 0) status = HTTPC_ERROR_ENCODING;
      s_last_packed = writer.length;
    } else {
      *length = writer.length;
      s_last_packed = 0;
    }
  }
  http.end();
  return status;
}

void describe(int status, char* out, size_t size) {
  if (status > 0) {
    snprintf(out, size, "HTTP %d", status);
  } else if (status == HTTPC_ERROR_TOO_LESS_RAM) {
    snprintf(out, size, "reply too large");
  } else if (status == HTTPC_ERROR_READ_TIMEOUT) {
    snprintf(out, size, "timed out");
  } else {
    snprintf(out, size, "no answer");
  }
}

// One reading of the feed. Returns whether it worked.
bool poll_once(const Settings& settings, FeedPlan* plan) {
  const FeedProvider provider = plan->provider(settings, millis());
  char url[160];
  if (provider == FeedProvider::Local) {
    feed_local_url(settings.local_host, url, sizeof(url));
  } else {
    feed_url(provider, settings.home_lat, settings.home_lon, feed_radius_nm(settings), url,
             sizeof(url));
  }

  const uint32_t started = millis();
  size_t length = 0;
  const int http = http_get(url, &length);
  const uint32_t took = millis() - started;

  std::vector<AircraftFix> fixes;
  FeedParseResult parsed;
  if (http == HTTP_CODE_OK) {
    parsed = feed_parse(s_body, length, &fixes);
  }
  const bool ok = http == HTTP_CODE_OK && parsed.ok;

  char error[32] = "";
  bool low_memory = false;
  if (ok) {
    plan->succeeded(settings, provider);
    // A receiver lists all it hears, so its reply is cut to the radar's reach;
    // and from any feed no more is kept than the panel holds, nearest first.
    feed_trim(&fixes, {settings.home_lat, settings.home_lon}, feed_radius_nm(settings), kFeedMost);
    if (provider == FeedProvider::Local) {
      parsed.with_position = static_cast<int>(fixes.size());
    }
  } else {
    plan->failed(settings, provider, http > 0 ? http : 0, millis(), s_retry_after_s);
    if (provider == FeedProvider::AdsbLol && http == 429) {
      Serial.printf("[feed] adsb.lol: daily allowance spent, retry after %lu s; reading adsb.fi meanwhile\n",
                    static_cast<unsigned long>(s_retry_after_s));
    }
    // No answer at all while internal memory is in pieces: the connection
    // could not be opened, and no feed is to blame.
    low_memory = http <= 0 && heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < LOW_MEMORY_BLOCK;
    if (http == HTTP_CODE_OK) {
      snprintf(error, sizeof(error), "reply not understood");
    } else {
      describe(http, error, sizeof(error));
    }
    Serial.printf("[feed] %s failed: %s after %lu ms (%lu in a row)\n",
                  feed_provider_name(provider), error, static_cast<unsigned long>(took),
                  static_cast<unsigned long>(plan->failures()));
  }

  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_status.provider = provider;
  snprintf(s_status.last_error, sizeof(s_status.last_error), "%s", error);
  s_status.failed_feeds = plan->failed_feeds();
  s_status.low_memory = low_memory;
  // A reading asked for before the radar moved is of the old place: the next
  // one, already due, is the one to show.
  const Settings current = settings_snapshot();
  const bool moved = current.home_lat != settings.home_lat || current.home_lon != settings.home_lon;
  if (ok && !moved) {
    s_fixes.swap(fixes);
    s_fixes_new = true;
  }
  if (ok) {
    s_status.ever_ok = true;
    s_status.last_ok_ms = millis();
    s_status.failures = 0;
    s_status.aircraft = parsed.with_position;
    s_status.last_bytes = static_cast<uint32_t>(length);
    s_status.last_took_ms = took;
  } else {
    ++s_status.failures;
  }
  xSemaphoreGive(s_lock);

  if (ok) {
    static uint32_t polls = 0;
    // Every reading at first, then one a minute or so: enough to see it is alive.
    if (polls < 5 || polls % 12 == 0) {
      Serial.printf("[feed] %s: %d aircraft, %u B (%u B as sent) in %lu ms\n",
                    feed_provider_name(provider), parsed.with_position,
                    static_cast<unsigned>(length),
                    static_cast<unsigned>(s_last_packed ? s_last_packed : length),
                    static_cast<unsigned long>(took));
    }
    ++polls;
  }
  return ok;
}

void lookup_once(uint32_t hex, const char* flight) {
  LookupInfo info;
  info.state = LookupInfo::kNotFound;
  char url[120];
  size_t length = 0;
  lookup_url_aircraft(hex, flight, url, sizeof(url));
  int http = http_get(url, &length);
  if (http == HTTP_CODE_OK) {
    info = lookup_parse(s_body, length);
  } else if (http == HTTP_CODE_NOT_FOUND && lookup_url_callsign(flight, url, sizeof(url))) {
    // The airframe is not in the database; the flight may still be.
    http = http_get(url, &length);
    if (http == HTTP_CODE_OK) {
      info = lookup_parse(s_body, length);
    }
  }
  Serial.printf("[lookup] %06lx %s: %s\n", static_cast<unsigned long>(hex), flight,
                info.state == LookupInfo::kReady ? "found" : "nothing known");

  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_lookup_answer.ready = true;
  s_lookup_answer.hex = hex;
  s_lookup_answer.info = info;
  xSemaphoreGive(s_lock);
}

// Ask planespotters.net which photograph it has, fetch it, and cut it to the
// box. Any failure along the way is simply "no photograph".
void photo_once(uint32_t hex, int box_w, int box_h, bool online) {
  PhotoImage image;
  if (online) {
    char url[160];
    size_t length = 0;
    photo_api_url(hex, url, sizeof(url));
    if (http_get(url, &length) == HTTP_CODE_OK) {
      const PhotoRef ref = photo_parse(s_body, length);
      const uint32_t started = millis();
      if (ref.found && http_get(ref.url, &length) == HTTP_CODE_OK &&
          photo_decode(reinterpret_cast<const uint8_t*>(s_body), length, box_w, box_h, &image)) {
        photo_credit(ref, image.credit, sizeof(image.credit)), snprintf(image.link, sizeof(image.link), "%s", ref.link);
      }
      Serial.printf("[photo] %06lx: %s, %u B, %lu ms\n", static_cast<unsigned long>(hex),
                    image.pixels != nullptr ? "shown" : ref.found ? "could not be used" : "none",
                    static_cast<unsigned>(length), static_cast<unsigned long>(millis() - started));
    }
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  // One not collected yet is replaced, not leaked.
  photo_free(&s_photo_answer.image);
  s_photo_answer.ready = true;
  s_photo_answer.hex = hex;
  s_photo_answer.image = image;
  xSemaphoreGive(s_lock);
}

// Rain radar: RainViewer's index says which picture is newest, then each tile
// of the plan is fetched and read. Nothing is fetched again while the picture
// and the plan are the ones already handed over. Any failure is "no rain".
void rain_once(const RainPlan& plan) {
  static uint32_t had_time = 0;
  static RainPlan had_plan;
  size_t length = 0;
  if (http_get(kRainIndexUrl, &length) != HTTP_CODE_OK) return;
  const RainFrame frame = rain_parse_index(s_body, length);
  if (!frame.found || (frame.time == had_time && plan == had_plan)) return;
  const uint32_t started = millis();
  RainMap map;
  if (!rain_map_begin(&map, plan)) return;
  int read = 0;
  size_t bytes = 0;
  for (int iy = 0; iy < plan.ny; ++iy) {
    for (int ix = 0; ix < plan.nx; ++ix) {
      char url[200];
      rain_tile_url(frame, plan, ix, iy, url, sizeof(url));
      if (http_get(url, &length) == HTTP_CODE_OK &&
          rain_map_add(&map, ix, iy, reinterpret_cast<const uint8_t*>(s_body), length)) {
        ++read;
        bytes += length;
      }
    }
  }
  Serial.printf("[rain] zoom %u, %d of %d tiles, %u B, %lu ms\n", plan.zoom, read, plan.nx * plan.ny,
                static_cast<unsigned>(bytes), static_cast<unsigned long>(millis() - started));
  if (read == 0) {
    rain_map_free(&map);
    return;
  }
  map.time = frame.time;
  const time_t now = time(nullptr);
  map.age_s = now > static_cast<time_t>(frame.time) ? static_cast<uint32_t>(now - frame.time) : 0;
  had_time = frame.time;
  had_plan = plan;
  xSemaphoreTake(s_lock, portMAX_DELAY);
  // One not collected yet is replaced, not leaked.
  rain_map_free(&s_rain_answer.map);
  s_rain_answer.map = map;
  s_rain_answer.ready = true;
  xSemaphoreGive(s_lock);
}

// Fetches for the search: the task's own GET, never faster than the feeds allow.
class PacedFetcher : public Fetcher {
 public:
  int get(const char* url, const char** body, size_t* length) override {
    const uint32_t since = millis() - last_ms_;
    if (last_ms_ != 0 && since < MIN_GAP_MS) {
      vTaskDelay(pdMS_TO_TICKS(MIN_GAP_MS - since));
    }
    const int http = http_get(url, length);
    last_ms_ = millis();
    *body = s_body;
    return http > 0 ? http : 0;
  }

 private:
  uint32_t last_ms_ = 0;
};

void follow_tell(const FollowReport& report) {
  xSemaphoreTake(s_lock, portMAX_DELAY);
  // The screen takes these every pass; a backlog means it has stopped caring.
  if (s_follow.on && s_follow_reports.size() < 8) {
    s_follow_reports.push_back(report);
  }
  xSemaphoreGive(s_lock);
}

// The other feed, for one more try when the first gives no answer and the
// owner has not fixed the choice.
FeedProvider other_feed(FeedProvider provider) {
  return provider == FeedProvider::AdsbFi ? FeedProvider::AdsbLol : FeedProvider::AdsbFi;
}

void poll_task(void*) {
  FeedPlan plan;
  PacedFetcher fetcher;
  uint32_t follow_hex = 0;
  uint32_t follow_next_ms = 0;
  uint32_t next_poll_ms = 0;
  uint32_t last_request_ms = 0;
  bool polled = false;
  RainRequest rain_waiting;

  for (;;) {
    // Woken early by a lookup or by poller_wake(); otherwise a short nap.
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));

    // HTTPS needs the network and, for the certificate dates, the clock.
    const bool online = WiFi.status() == WL_CONNECTED && net_time_synced();
    const Settings settings = settings_snapshot();

    LookupRequest lookup;
    PhotoRequest photo;
    RainRequest rain;
    bool wake = false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    rain = s_rain_request;
    s_rain_request.pending = false;
    lookup = s_lookup_request;
    s_lookup_request.pending = false;
    photo = s_photo_request;
    s_photo_request.pending = false;
    wake = s_wake;
    s_wake = false;
    const bool paused = s_paused;
    const bool following = s_follow.on;
    const bool searching = s_follow.searching;
    char query[sizeof(s_follow.query)];
    memcpy(query, s_follow.query, sizeof(query));
    s_follow.searching = false;
    const uint32_t known_hex = s_follow.known_hex;
    s_follow.known_hex = 0;
    xSemaphoreGive(s_lock);
    if (known_hex != 0) {
      follow_hex = known_hex;
      follow_next_ms = millis() + settings.poll_s * 1000u;
    }

    if (lookup.pending) {
      if (online) {
        JobMeter meter(NetJob::Lookup);
        lookup_once(lookup.hex, lookup.flight);
      } else {
        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_lookup_answer.ready = true;
        s_lookup_answer.hex = lookup.hex;
        s_lookup_answer.info = LookupInfo();
        s_lookup_answer.info.state = LookupInfo::kNotFound;
        xSemaphoreGive(s_lock);
      }
    }

    if (photo.pending) {
      JobMeter meter(NetJob::Photo);
      photo_once(photo.hex, photo.box_w, photo.box_h, online);
    }

    if (rain.pending) rain_waiting = rain;

    if (wake) {
      next_poll_ms = millis();
    }
    const bool due = !polled || static_cast<int32_t>(millis() - next_poll_ms) >= 0;
    const bool spaced = !polled || millis() - last_request_ms >= MIN_GAP_MS;
    if (paused) {
      // The screen is dark and no alert is wanted: nothing is fetched. The
      // first reading is due the moment that ends.
      next_poll_ms = millis();
      follow_next_ms = millis();
    } else if (following) {
      const FeedProvider first = feed_wide(plan.provider(settings, millis()));
      const bool may_switch = settings.feed == FeedChoice::Automatic || settings.feed == FeedChoice::Local;
      FollowReport report;
      JobMeter meter(NetJob::Follow);
      if (searching) {
        follow_hex = 0;
        SearchResult result = online ? flight_search(query, first, fetcher, &report.fix)
                                     : SearchResult::Failed;
        if (result == SearchResult::Failed && online && may_switch && !plan.lol_spent(millis())) {
          result = flight_search(query, other_feed(first), fetcher, &report.fix);
        }
        report.kind = result == SearchResult::Found    ? FollowReport::Found
                      : result == SearchResult::Failed ? FollowReport::Failed
                                                       : FollowReport::NotFound;
        Serial.printf("[follow] %s: %s\n", query,
                      result == SearchResult::Found    ? report.fix.flight
                      : result == SearchResult::Failed ? "the feed did not answer"
                                                       : "not found");
        if (result == SearchResult::Found) {
          follow_hex = report.fix.hex;
          follow_next_ms = millis() + settings.poll_s * 1000u;
        }
        follow_tell(report);
      } else if (follow_hex != 0 && online &&
                 static_cast<int32_t>(millis() - follow_next_ms) >= 0) {
        SearchResult result = flight_refresh(follow_hex, first, fetcher, &report.fix);
        if (result == SearchResult::Failed && may_switch && !plan.lol_spent(millis())) {
          result = flight_refresh(follow_hex, other_feed(first), fetcher, &report.fix);
        }
        // Heard: as often as the owner's interval. Not heard: twice a minute
        // is plenty to notice it coming back.
        const uint32_t wait_s = result == SearchResult::Found ? settings.poll_s : 30;
        follow_next_ms = millis() + (wait_s < 5 ? 5 : wait_s) * 1000u;
        if (result != SearchResult::Failed) {
          report.kind = result == SearchResult::Found ? FollowReport::Fix : FollowReport::Missed;
          follow_tell(report);
        }
      }
      // The aircraft near home are read again as soon as following stops.
      next_poll_ms = millis();
    } else if (online && settings.has_home && due && spaced) {
      polled = true;
      last_request_ms = millis();
      JobMeter meter(NetJob::Reading);
      poll_once(settings, &plan);
      next_poll_ms = last_request_ms + plan.wait_ms(settings, plan.provider(settings, millis()));
    }

    // Rain comes after the aircraft, never before them: it is up to ten
    // downloads, and a radar that has just moved should fill first. Not with
    // the screen dark: there is nobody to show it to.
    if (rain_waiting.pending && !paused) {
      rain_waiting.pending = false;
      if (online) {
        JobMeter meter(NetJob::Rain);
        rain_once(rain_waiting.plan);
      }
    }

    // Update checks and installs are this task's too: one TLS session at a time.
    {
      JobMeter meter(NetJob::Update);
      updater_service();
    }
  }
}

}  // namespace

void poller_begin() {
  s_lock = xSemaphoreCreateMutex();
  s_body = static_cast<char*>(psram_alloc(BODY_MAX));
  if (s_body == nullptr) {
    Serial.println("[feed] no memory for the reply buffer; the radar stays empty");
    return;
  }
  s_body[0] = '\0';
  // Without these replies are simply asked for uncompressed.
  s_packed = static_cast<char*>(psram_alloc(PACKED_MAX));
  s_inflater = static_cast<tinfl_decompressor*>(psram_alloc(sizeof(tinfl_decompressor)));
  xTaskCreatePinnedToCore(poll_task, "sky_poll", TASK_STACK, nullptr, TASK_PRIORITY, &s_task,
                          TASK_CORE);
  Serial.printf("[feed] poll task on core %d, %u B reply buffer\n", static_cast<int>(TASK_CORE),
                static_cast<unsigned>(BODY_MAX));
}

bool poller_take(std::vector<AircraftFix>* out) {
  if (s_lock == nullptr) {
    return false;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool fresh = s_fixes_new;
  if (fresh) {
    out->swap(s_fixes);
    s_fixes.clear();
    s_fixes_new = false;
  }
  xSemaphoreGive(s_lock);
  return fresh;
}

PollStatus poller_status() {
  if (s_lock == nullptr) {
    return PollStatus();
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const PollStatus copy = s_status;
  xSemaphoreGive(s_lock);
  return copy;
}

void poller_set_paused(bool paused) {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool changed = s_paused != paused;
  s_paused = paused;
  xSemaphoreGive(s_lock);
  if (changed) {
    Serial.printf("[feed] %s\n", paused ? "paused: the screen is off" : "reading again");
    xTaskNotifyGive(s_task);
  }
}

void poller_wake() {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_wake = true;
  // What is waiting to be collected was read for the old place or the old range.
  s_fixes_new = false;
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

void poller_request_lookup(uint32_t hex, const char* flight) {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_lookup_request.pending = true;
  s_lookup_request.hex = hex;
  snprintf(s_lookup_request.flight, sizeof(s_lookup_request.flight), "%s",
           flight != nullptr ? flight : "");
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

void poller_follow_start(const char* query, uint32_t hex) {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_follow.on = true;
  s_follow.searching = hex == 0;
  s_follow.known_hex = hex;
  snprintf(s_follow.query, sizeof(s_follow.query), "%s", query);
  s_follow_reports.clear();
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

void poller_follow_stop() {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_follow.on = false;
  s_follow.searching = false;
  s_follow_reports.clear();
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

bool poller_take_follow(FollowReport* out) {
  if (s_lock == nullptr) {
    return false;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool have = !s_follow_reports.empty();
  if (have) {
    *out = s_follow_reports.front();
    s_follow_reports.erase(s_follow_reports.begin());
  }
  xSemaphoreGive(s_lock);
  return have;
}

void poller_request_rain(const RainPlan& plan) {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_rain_request.pending = true;
  s_rain_request.plan = plan;
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

bool poller_take_rain(RainMap* out) {
  if (s_lock == nullptr) {
    return false;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool ready = s_rain_answer.ready;
  if (ready) {
    *out = s_rain_answer.map;
    s_rain_answer.map = RainMap();
    s_rain_answer.ready = false;
  }
  xSemaphoreGive(s_lock);
  return ready;
}

void poller_request_photo(uint32_t hex, int box_w, int box_h) {
  if (s_task == nullptr) {
    return;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_photo_request.pending = true;
  s_photo_request.hex = hex;
  s_photo_request.box_w = box_w;
  s_photo_request.box_h = box_h;
  xSemaphoreGive(s_lock);
  xTaskNotifyGive(s_task);
}

bool poller_take_photo(uint32_t* hex, PhotoImage* out) {
  if (s_lock == nullptr) {
    return false;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool ready = s_photo_answer.ready;
  if (ready) {
    *hex = s_photo_answer.hex;
    *out = s_photo_answer.image;
    s_photo_answer.image = PhotoImage();
    s_photo_answer.ready = false;
  }
  xSemaphoreGive(s_lock);
  return ready;
}

bool poller_take_lookup(uint32_t* hex, LookupInfo* out) {
  if (s_lock == nullptr) {
    return false;
  }
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const bool ready = s_lookup_answer.ready;
  if (ready) {
    *hex = s_lookup_answer.hex;
    *out = s_lookup_answer.info;
    s_lookup_answer.ready = false;
  }
  xSemaphoreGive(s_lock);
  return ready;
}

void poller_job_memory(int32_t kept[static_cast<int>(NetJob::Count)], NetJob* running) {
  for (int i = 0; i < static_cast<int>(NetJob::Count); ++i) kept[i] = s_job_kept[i];
  if (running) *running = s_job_running;
}
