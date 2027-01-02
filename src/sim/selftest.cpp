#include "core/plain_text.h"
#include "core/rain.h"
#include "rain_fixture.h"
#include "core/settings_model.h"
#include "selftest.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "core/aircraft.h"
#include "core/alert_engine.h"
#include "core/feed_parse.h"
#include "core/feed_plan.h"
#include "core/lookup.h"
#include "core/photo.h"
#include "core/symbols.h"
#include "core/follow.h"
#include "core/format.h"
#include "core/geo.h"
#include "core/mock_traffic.h"

namespace {

int s_failed = 0, s_checks = 0;

void check(bool ok, const char* what) {
  ++s_checks;
  if (!ok) { ++s_failed; printf("FAIL  %s\n", what); }
}
bool close_to(double a, double b, double tolerance) { return fabs(a - b) <= tolerance; }

bool read_file(const char* path, std::string* out) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  out->clear();
  char buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) out->append(buf, n);
  fclose(f);
  return true;
}

void test_geo() {
  const geo::LatLon heathrow{51.4700, -0.4543}, gatwick{51.1537, -0.1821};
  check(close_to(geo::distance_nm(heathrow, gatwick), 21.6, 0.3), "LHR to LGW is about 21.6 nm");
  check(close_to(geo::bearing_deg(heathrow, gatwick), 151.7, 1.0), "LHR to LGW bears about 152");
  const geo::LatLon there = geo::destination(heathrow, 90, 60);
  check(close_to(geo::distance_nm(heathrow, there), 60, 0.01), "destination() goes the distance asked");
  check(close_to(geo::bearing_deg(heathrow, there), 90, 0.7), "destination() goes the way asked");
  geo::Projection p{heathrow, 4.0, 300, 314};
  double x, y;
  p.to_xy(geo::destination(heathrow, 0, 10), &x, &y);
  check(close_to(x, 300, 0.01) && close_to(y, 274, 0.01), "10 nm north projects 40 px up");
  check(!strcmp(geo::compass8(318), "NW") && !strcmp(geo::compass8(359), "N"), "compass points");
}

void test_parser() {
  const char* body =
      "{\"now\":1765500000123,\"total\":4,\"ac\":["
      "{\"hex\":\"400a17\",\"flight\":\"BAW117  \",\"r\":\"G-VIIX\",\"t\":\"B772\",\"alt_baro\":11200,"
      "\"gs\":312.4,\"track\":275.1,\"baro_rate\":2112,\"nav_altitude_mcp\":14016,\"squawk\":\"2241\",\"lat\":51.5,\"lon\":-0.9,\"seen_pos\":0.4},"
      "{\"hex\":\"4cac55\",\"flight\":\"EZY804  \",\"alt_baro\":\"ground\",\"gs\":0,\"lat\":51.15,\"lon\":-0.18},"
      "{\"hex\":\"~43c6f1\",\"flight\":\"RRR4521 \",\"t\":\"A400\",\"alt_baro\":9000,\"dbFlags\":1,\"squawk\":\"7700\","
      "\"true_heading\":135,\"lat\":51.7,\"lon\":-1.3},"
      "{\"hex\":\"abc123\",\"flight\":\"NOPOS   \",\"alt_baro\":30000}"
      "]}";
  std::vector<AircraftFix> out;
  const FeedParseResult r = feed_parse(body, strlen(body), &out);
  check(r.ok && r.total == 4 && r.with_position == 3 && out.size() == 3, "parser keeps entries with a position");
  check(close_to(r.now_s, 1765500000.123, 0.01), "parser reads now in milliseconds");
  if (out.size() == 3) {
    check(out[0].hex == 0x400A17 && !strcmp(out[0].flight, "BAW117") && !strcmp(out[0].reg, "G-VIIX"), "callsign trimmed");
    check(out[0].alt_ft == 11200 && out[0].squawk == 2241 && close_to(out[0].vs, 2112, 1), "numbers read");
    check(out[0].sel_alt_ft == 14000, "selected altitude, sent in 32 ft steps, to the nearest hundred");
    check(out[1].sel_alt_ft == kAltUnknown, "no selected altitude where none is sent");
    check(out[1].on_ground && out[1].alt_ft == 0, "alt_baro \"ground\"");
    check(out[2].military && out[2].hex == 0x43C6F1 && out[2].squawk == 7700, "military flag, ~hex, squawk");
    check(close_to(out[2].track, 135, 0.01), "true_heading stands in for track");
  }
  out.clear();
  check(!feed_parse("{\"msg\":\"rate limited\"}", 22, &out).ok, "a reply with no aircraft array is not ok");
  check(!feed_parse("<html>", 6, &out).ok, "a body that is not JSON is not ok");

  // Recorded replies, when the test is run from the repository root.
  for (const char* path : {"test/fixtures/live_fi_50.json", "test/fixtures/live_lol_50.json"}) {
    std::string file;
    if (!read_file(path, &file)) { printf("skip  %s (not found)\n", path); continue; }
    out.clear();
    const FeedParseResult live = feed_parse(file.data(), file.size(), &out);
    check(live.ok && live.with_position > 20, path);
    bool sane = true;
    for (const AircraftFix& f : out)
      if (f.lat < 50 || f.lat > 53 || f.lon < -2.5 || f.lon > 2) sane = false;
    check(sane, "recorded positions are round London");
  }
}

void test_lookup() {
  char url[120];
  lookup_url_aircraft(0x400A17, "BAW117 ", url, sizeof url);
  check(!strcmp(url, "https://api.adsbdb.com/v0/aircraft/400a17?callsign=BAW117"), "lookup address with a callsign");
  lookup_url_aircraft(0x43C6F1, "", url, sizeof url);
  check(!strcmp(url, "https://api.adsbdb.com/v0/aircraft/43c6f1"), "lookup address without one");
  check(!lookup_url_callsign("", url, sizeof url), "no callsign, no callsign lookup");

  const char* unknown = "{\"response\":\"unknown aircraft\"}";
  check(lookup_parse(unknown, strlen(unknown)).state == LookupInfo::kNotFound, "unknown aircraft is not found");
  check(lookup_parse("<html>", 6).state == LookupInfo::kNotFound, "a lookup that is not JSON is not found");

  std::string file;
  if (read_file("test/fixtures/adsbdb_aircraft_route.json", &file)) {
    const LookupInfo info = lookup_parse(file.data(), file.size());
    check(info.state == LookupInfo::kReady && !strcmp(info.operator_name, "British Airways"), "route lookup names the airline");
    check(!strcmp(info.from_code, "LHR") && !strcmp(info.from_name, "London"), "route lookup: origin");
    check(!strcmp(info.to_code, "JFK") && !strcmp(info.to_name, "New York"), "route lookup: destination");
    check(strstr(info.type_name, "Lindstrand") == info.type_name, "route lookup: maker and type");
  } else printf("skip  adsbdb_aircraft_route.json (not found)\n");
  if (read_file("test/fixtures/adsbdb_callsign.json", &file)) {
    const LookupInfo info = lookup_parse(file.data(), file.size());
    check(info.state == LookupInfo::kReady && !strcmp(info.operator_name, "easyJet") && info.from_code[0] && info.type_name[0] == 0,
          "callsign lookup gives the route alone");
  } else printf("skip  adsbdb_callsign.json (not found)\n");
}

void test_feed_plan() {
  Settings st;
  st.range_nm = 50; st.al_mil = true; st.al_mil_nm = 25;
  check(feed_radius_nm(st) == 62, "radius: the range and a margin");
  st.range_nm = 10;
  check(feed_radius_nm(st) == 32, "radius: the alert range when it is wider");
  st.al_mil = false;
  check(feed_radius_nm(st) == 14, "radius: alert off, the range alone");
  st.range_nm = 250;
  check(feed_radius_nm(st) == 250, "radius: never more than 250 nm");

  char url[160];
  feed_url(FeedProvider::AdsbFi, 51.28, -0.78, 62, url, sizeof url);
  check(!strcmp(url, "https://opendata.adsb.fi/api/v3/lat/51.2800/lon/-0.7800/dist/62"), "adsb.fi address");
  feed_url(FeedProvider::AdsbLol, 51.28, -0.78, 62, url, sizeof url);
  check(!strcmp(url, "https://api.adsb.lol/v2/point/51.2800/-0.7800/62"), "adsb.lol address");

  st = Settings();
  st.feed = FeedChoice::Automatic;
  st.poll_s = 5;
  FeedPlan plan;
  check(plan.provider(st, 0) == FeedProvider::AdsbFi && plan.wait_ms(st) == 5000, "automatic starts on adsb.fi at the set interval");
  plan.failed(st, FeedProvider::AdsbFi, 0, 1000);
  check(plan.wait_ms(st) == 10000 && plan.provider(st, 1000) == FeedProvider::AdsbFi, "one failure doubles the wait");
  plan.failed(st, FeedProvider::AdsbFi, 0, 2000);
  plan.failed(st, FeedProvider::AdsbFi, 503, 3000);
  check(plan.provider(st, 3000) == FeedProvider::AdsbLol && plan.wait_ms(st) == 5000, "three failures move to adsb.lol");
  plan.succeeded(st, FeedProvider::AdsbLol);
  check(plan.provider(st, 3000 + 4 * 60000) == FeedProvider::AdsbLol, "stays on adsb.lol for five minutes");
  check(plan.provider(st, 3000 + 5 * 60000) == FeedProvider::AdsbFi, "then tries adsb.fi again");
  plan.succeeded(st, FeedProvider::AdsbFi);
  check(plan.provider(st, 3000 + 6 * 60000) == FeedProvider::AdsbFi, "and stays when it answers");
  plan.failed(st, FeedProvider::AdsbFi, 429, 0);
  check(plan.wait_ms(st) == 60000, "a 429 waits a minute");
  {
    // adsb.lol's allowance is by the day: when it is spent, adsb.fi is read.
    Settings lol = st;
    lol.feed = FeedChoice::AdsbLol;
    FeedPlan spent;
    check(spent.provider(lol, 0) == FeedProvider::AdsbLol, "adsb.lol is read when chosen");
    spent.failed(lol, FeedProvider::AdsbLol, 429, 1000, 7200);
    check(spent.provider(lol, 2000) == FeedProvider::AdsbFi && spent.wait_ms(lol) == 5000,
          "a 429 from adsb.lol moves to adsb.fi at once");
    check(spent.provider(lol, 1000 + 7199 * 1000u) == FeedProvider::AdsbFi, "and stays for as long as it said");
    check(spent.provider(lol, 1000 + 7200 * 1000u) == FeedProvider::AdsbLol, "then adsb.lol is read again");
    FeedPlan unsaid;
    unsaid.failed(lol, FeedProvider::AdsbLol, 429, 0);
    check(unsaid.provider(lol, 3599 * 1000u) == FeedProvider::AdsbFi && unsaid.provider(lol, 3600 * 1000u) == FeedProvider::AdsbLol,
          "an hour when it gave no time");
  }
  {
    // The banner: which feeds failed since the last good reading.
    Settings aut = st;
    aut.feed = FeedChoice::Automatic;
    FeedPlan p;
    char text[64];
    for (uint32_t i = 0; i < 3; ++i) p.failed(aut, FeedProvider::AdsbFi, 0, i);
    feed_trouble(FeedProvider::AdsbFi, p.failed_feeds(), "", false, text, sizeof text);
    check(!strcmp(text, "adsb.fi is not answering (no answer)"), "banner: one feed failing is named");
    p.failed(aut, FeedProvider::AdsbLol, 503, 4);
    feed_trouble(FeedProvider::AdsbLol, p.failed_feeds(), "HTTP 503", false, text, sizeof text);
    check(!strcmp(text, "Cannot reach adsb.fi or adsb.lol (HTTP 503)"), "banner: both failing says so");
    feed_trouble(FeedProvider::AdsbLol, p.failed_feeds(), "no answer", true, text, sizeof text);
    check(!strcmp(text, "Cannot connect: memory low"), "banner: low memory blames no feed");
    p.succeeded(aut, FeedProvider::AdsbLol);
    check(p.failed_feeds() == 0, "banner: a good reading clears the record");
    feed_trouble(FeedProvider::Local, 0, "timed out", false, text, sizeof text);
    check(!strcmp(text, "Your receiver is not answering (timed out)"), "banner: the receiver");
    feed_trouble(FeedProvider::AdsbFi, 1u << 2, "no answer", false, text, sizeof text);
    check(!strcmp(text, "Cannot reach your receiver or adsb.fi (no answer)"), "banner: receiver and its stand-in");
  }
  st.feed = FeedChoice::AdsbLol;
  check(plan.provider(st, 0) == FeedProvider::AdsbLol, "a chosen feed is the one asked");
  st.feed = FeedChoice::AdsbFi;
  FeedPlan fixed;
  for (int i = 0; i < 10; ++i) fixed.failed(st, FeedProvider::AdsbFi, 0, i);
  check(fixed.provider(st, 100) == FeedProvider::AdsbFi, "a chosen feed never falls back");
  check(fixed.wait_ms(st) == 60000, "the wait stops growing at a minute");
}

void test_photo() {
  char url[80];
  photo_api_url(0x3C6542, url, sizeof url);
  check(!strcmp(url, "https://api.planespotters.net/pub/photos/hex/3c6542"), "photo address");
  std::string file;
  if (read_file("test/fixtures/planespotters_photo.json", &file)) {
    const PhotoRef ref = photo_parse(file.data(), file.size());
    check(ref.found && strstr(ref.url, "https://t.plnspttrs.net/") == ref.url && strstr(ref.url, "_280.jpg"), "photo reply: the large thumbnail");
    check(!strcmp(ref.photographer, "Gerrit Griem"), "photo reply: the photographer");
    char credit[80];
    photo_credit(ref, credit, sizeof credit);
    check(!strncmp(credit, "\xC2\xA9 Gerrit Griem", 14) && strstr(credit, "planespotters.net"), "credit is the copyright sign, the photographer and the site");
    check(!strncmp(ref.link, "https://www.planespotters.net/photo/1993218/", 44), "and the link back to the photograph is kept");
  } else printf("skip  planespotters_photo.json (not found)\n");
  check(!photo_parse("{\"photos\":[]}", 13).found, "no photograph is not found");
  const char* elsewhere = "{\"photos\":[{\"thumbnail_large\":{\"src\":\"https://example.com/a.jpg\"},\"photographer\":\"x\"}]}";
  check(!photo_parse(elsewhere, strlen(elsewhere)).found, "a picture on another host is refused");
  const char* odd_link = "{\"photos\":[{\"thumbnail\":{\"src\":\"https://t.plnspttrs.net/a.jpg\"},\"link\":\"https://example.com/x\"}]}";
  const PhotoRef odd = photo_parse(odd_link, strlen(odd_link));
  check(odd.found && odd.link[0] == '\0', "a link to anywhere else is dropped");

  PhotoImage image;
  if (read_file("test/fixtures/photo_sample.jpg", &file)) {
    const bool ok = photo_decode(reinterpret_cast<const uint8_t*>(file.data()), file.size(), 376, 196, &image);
    check(ok && image.width == 294 && image.height == 196 && image.pixels, "a progressive JPEG decodes whole, fitted inside the box");
    // Sky at the top (blue the strongest), grass at the foot (green the strongest).
    if (ok) {
      const uint16_t sky = image.pixels[10 * image.width + 10], grass = image.pixels[190 * image.width + 10];
      check((sky & 0x1F) > (sky >> 11) && ((grass >> 5) & 0x3F) / 2 > (grass & 0x1F), "and the picture is the right way up and in colour");
    }
    photo_free(&image);
    check(image.pixels == nullptr, "freeing empties the image");
  } else printf("skip  photo_sample.jpg (not found)\n");
  check(!photo_decode(reinterpret_cast<const uint8_t*>("not a jpeg at all"), 17, 376, 196, &image) && !image.pixels, "rubbish does not decode");
}

// Answers from a table, and remembers what was asked.
class FakeFetcher : public Fetcher {
 public:
  struct Answer { const char* part; int status; std::string body; };
  std::vector<Answer> answers;
  std::vector<std::string> asked;
  int get(const char* url, const char** body, size_t* length) override {
    asked.push_back(url);
    for (const Answer& a : answers) {
      if (strstr(url, a.part) != nullptr) {
        last_ = a.body;
        *body = last_.data();
        *length = last_.size();
        return a.status;
      }
    }
    return 0;
  }
 private:
  std::string last_;
};

void test_follow() {
  char q[12];
  check(search_clean(" ba 117 ", q, sizeof q) && !strcmp(q, "BA117"), "a search is tidied to capitals without spaces");
  check(search_clean("g-viix", q, sizeof q) && !strcmp(q, "G-VIIX"), "a registration keeps its hyphen");
  check(!search_clean("A", q, sizeof q) && !search_clean("BA*1", q, sizeof q) && !search_clean("ABCDEFGHI", q, sizeof q),
        "too short, too long or odd characters are refused");
  check(search_is_flight_number("BA117") && search_is_flight_number("U22153") && search_is_flight_number("5X12"),
        "flight numbers are recognised");
  check(!search_is_flight_number("BAW117") && !search_is_flight_number("EZY96BA") && !search_is_flight_number("G-VIIX") &&
        !search_is_flight_number("12345"), "callsigns and registrations are not flight numbers");
  char url[96];
  search_url(FeedProvider::AdsbFi, SearchKind::Registration, "G-VIIX", url, sizeof url);
  check(!strcmp(url, "https://opendata.adsb.fi/api/v2/registration/G-VIIX"), "adsb.fi registration address");
  search_url(FeedProvider::AdsbLol, SearchKind::Registration, "G-VIIX", url, sizeof url);
  check(!strcmp(url, "https://api.adsb.lol/v2/reg/G-VIIX"), "adsb.lol registration address");
  search_url(FeedProvider::AdsbLol, SearchKind::Callsign, "BAW117", url, sizeof url);
  check(!strcmp(url, "https://api.adsb.lol/v2/callsign/BAW117"), "adsb.lol callsign address");

  const std::string none = "{\"ac\":[],\"msg\":\"No error\",\"now\":1797147700002,\"total\":0}";
  const std::string one = "{\"ac\":[{\"hex\":\"400a17\",\"flight\":\"BAW117  \",\"r\":\"G-VIIX\",\"t\":\"B772\","
                          "\"alt_baro\":38000,\"gs\":478.0,\"track\":265.0,\"lat\":53.1,\"lon\":-20.5,\"seen_pos\":0.4}],"
                          "\"now\":1797147700002,\"total\":1}";
  const std::string route = "{\"response\":{\"flightroute\":{\"callsign\":\"BA117\",\"callsign_icao\":\"BAW117\","
                            "\"airline\":{\"name\":\"British Airways\"},\"origin\":{\"iata_code\":\"LHR\",\"latitude\":51.47,"
                            "\"longitude\":-0.46},\"destination\":{\"iata_code\":\"JFK\",\"latitude\":40.64,\"longitude\":-73.78}}}}";
  AircraftFix fix;
  {
    FakeFetcher f;
    f.answers = {{"v2/callsign/BAW117", 200, one}, {"v2/callsign/BA117", 200, none}, {"adsbdb.com/v0/callsign/BA117", 200, route}};
    check(flight_search("BA117", FeedProvider::AdsbFi, f, &fix) == SearchResult::Found && fix.hex == 0x400A17,
          "a flight number is found under the callsign it is flown as");
    check(f.asked.size() == 3 && f.asked[1].find("adsbdb") != std::string::npos, "by asking the route database for that callsign");
  }
  {
    FakeFetcher f;
    f.answers = {{"registration/G-VIIX", 200, one}};
    check(flight_search("G-VIIX", FeedProvider::AdsbFi, f, &fix) == SearchResult::Found && f.asked.size() == 1,
          "a registration is asked for as one, at once");
  }
  {
    FakeFetcher f;
    f.answers = {{"opendata.adsb.fi", 200, none}};
    check(flight_search("XYZ999", FeedProvider::AdsbFi, f, &fix) == SearchResult::NotFound, "nothing by that name is not found");
    FakeFetcher dead;
    check(flight_search("XYZ999", FeedProvider::AdsbFi, dead, &fix) == SearchResult::Failed, "no answer at all is a failure, not 'not found'");
    check(flight_refresh(0x400A17, FeedProvider::AdsbFi, f, &fix) == SearchResult::NotFound &&
          f.asked.back() == "https://opendata.adsb.fi/api/v2/hex/400a17", "a followed flight is asked after by its address");
  }

  std::string file;
  if (read_file("test/fixtures/adsbdb_aircraft_route.json", &file)) {
    const LookupInfo info = lookup_parse(file.data(), file.size());
    check(info.has_from && info.has_to && fabs(info.to_lat - 40.6398) < 0.01 && fabs(info.to_lon + 73.7789) < 0.01,
          "a route lookup keeps where the airports are");
    check(!strcmp(info.callsign_icao, "BAW117"), "and the callsign the flight is flown under");
  }

  // Following: live, then out of reach, then arrived.
  const geo::LatLon lhr{51.4706, -0.46194}, jfk{40.6398, -73.7789};
  FlightFollow follow;
  follow.set_home({51.5, -0.12});
  check(follow.state(0) == FlightFollow::State::Off, "nothing is followed to begin with");
  follow.start("BA117");
  check(follow.state(1000) == FlightFollow::State::Searching, "a search is under way once started");
  FollowReport report;
  report.kind = FollowReport::NotFound;
  follow.report(report, 2000);
  check(follow.state(2000) == FlightFollow::State::NotFound && !follow.has_aircraft(), "not found is remembered");

  follow.start("BA117");
  report.kind = FollowReport::Found;
  report.fix.hex = 0x400A17;
  snprintf(report.fix.flight, sizeof report.fix.flight, "BAW117");
  report.fix.lat = 53.1; report.fix.lon = -20.5; report.fix.has_pos = true;
  report.fix.alt_ft = 38000; report.fix.gs = 480; report.fix.track = 265;
  const uint32_t t0 = 100000;
  follow.report(report, t0);
  check(follow.state(t0) == FlightFollow::State::Live && follow.hex() == 0x400A17, "a flight found is live");
  check(follow.aircraft().dist_nm > 700 && follow.aircraft().dist_nm < 900, "its distance from home is worked out");
  const geo::LatLon soon = follow.position_at(t0 + 60000);
  check(fabs(geo::distance_nm({53.1, -20.5}, soon) - 8.0) < 0.2, "between fixes it is carried forward at its speed");
  check(follow.to_go_nm(t0) < 0 && follow.progress(t0) < 0 && follow.minutes_left(t0) < 0, "with no route, nothing is said of the way to go");

  // Twenty minutes of silence with no route known: guessed on its heading, then given up.
  check(follow.state(t0 + 20 * 60000) == FlightFollow::State::Estimated, "silence turns it into an estimate");
  check(follow.state(t0 + 40 * 60000) == FlightFollow::State::Lost, "with no route the guess is given up after half an hour");

  follow.set_route(true, lhr, "LHR", true, jfk, "JFK");
  const double left0 = follow.to_go_nm(t0);
  check(left0 > 2100 && left0 < 2400 && follow.progress(t0) > 0.2 && follow.progress(t0) < 0.35, "with a route, the way to go is known");
  const uint32_t hour = 3600000;
  check(follow.state(t0 + hour) == FlightFollow::State::Estimated, "an hour unheard it is still estimated along its route");
  const geo::LatLon est = follow.position_at(t0 + hour);
  check(fabs(geo::distance_nm({53.1, -20.5}, est) - 480) < 2 && fabs(follow.to_go_nm(t0 + hour) - (left0 - 480)) < 2,
        "the estimate moves toward the destination at the speed last seen");
  check(follow.minutes_left(t0 + hour) < follow.minutes_left(t0), "and the time left runs down");
  check(follow.state(t0 + 6 * hour) == FlightFollow::State::Arrived, "long enough unheard, it should have arrived");
  const geo::LatLon end = follow.position_at(t0 + 6 * hour);
  check(geo::distance_nm(end, jfk) < 0.1, "and the estimate stops at the destination");

  // Heard again: live, from where it really is.
  report.kind = FollowReport::Fix;
  report.fix.lat = 47.0; report.fix.lon = -52.0;
  follow.report(report, t0 + 3 * hour);
  check(follow.state(t0 + 3 * hour) == FlightFollow::State::Live && follow.track().size() == 2, "heard again, it is live and the track grows");
  // A feed still listing it with a position minutes old is not news of where it is.
  report.fix.seen_pos = 600;
  report.fix.lat = 46.0;
  follow.report(report, t0 + 3 * hour + 120000);
  check(follow.state(t0 + 3 * hour + 120000) == FlightFollow::State::Estimated && follow.track().size() == 2 &&
        fabs(follow.aircraft().lat - 47.0) < 1e-6, "a stale position from the feed does not count as hearing it");
  report.fix.seen_pos = 0;
  report.fix.on_ground = true;
  report.fix.lat = 40.64; report.fix.lon = -73.78;
  follow.report(report, t0 + 5 * hour);
  check(follow.state(t0 + 9 * hour) == FlightFollow::State::Landed, "on the ground, it has landed and stays so");
  follow.stop();
  check(follow.state(0) == FlightFollow::State::Off && !follow.has_aircraft(), "stopping forgets the flight");

  // Taken over from the radar: found at once, with the track it had.
  Aircraft known;
  known.hex = 0x406C2D;
  snprintf(known.flight, sizeof known.flight, "EXS71B");
  known.lat = 51.0; known.lon = -1.2; known.has_pos = true;
  known.alt_ft = 37000; known.gs = 440; known.track = 175;
  known.fix_ms = 500000 - 4000;
  const std::vector<TrailPoint> tail = {{51.3f, -1.25f, 37000, 380000}, {51.15f, -1.22f, 37000, 440000}};
  follow.adopt(known, tail, 500000);
  check(follow.state(500000) == FlightFollow::State::Live && follow.hex() == 0x406C2D && !strcmp(follow.query(), "EXS71B"),
        "an aircraft on the radar is followed without a search");
  check(follow.track().size() == 2 && follow.silent_ms(500000) >= 3900 && follow.silent_ms(500000) <= 4100,
        "and keeps the track and the age of its last position");
}

void test_symbols() {
  struct { const char* type; const char* category; AircraftShape want; } cases[] = {
      {"A320", "A3", AircraftShape::Narrow},   {"B38M", "", AircraftShape::Narrow},    {"A319", "", AircraftShape::Narrow},
      {"B752", "", AircraftShape::Narrow},     {"B463", "", AircraftShape::Narrow},    {"SU95", "", AircraftShape::Narrow},
      {"B77W", "A5", AircraftShape::Wide},     {"A306", "", AircraftShape::Wide},      {"A310", "", AircraftShape::Wide},
      {"B744", "A5", AircraftShape::Heavy},    {"A388", "", AircraftShape::Heavy},
      {"C56X", "A2", AircraftShape::SmallJet}, {"E145", "", AircraftShape::SmallJet},  {"H25B", "", AircraftShape::SmallJet},
      {"AT76", "", AircraftShape::Turboprop},  {"DH8D", "", AircraftShape::Turboprop},
      {"C172", "", AircraftShape::Light},      {"PA28", "A1", AircraftShape::Light},   {"PC12", "A1", AircraftShape::Light},
      {"EC35", "A7", AircraftShape::Helicopter}, {"AS50", "", AircraftShape::Helicopter}, {"A109", "", AircraftShape::Helicopter},
      {"H145", "", AircraftShape::Helicopter},
      {"ASK2", "B1", AircraftShape::Glider},   {"", "B1", AircraftShape::Glider},
      {"BALL", "", AircraftShape::Balloon},    {"", "B2", AircraftShape::Balloon},
      {"EUFI", "", AircraftShape::FastJet},    {"A10", "", AircraftShape::FastJet},    {"SU27", "", AircraftShape::FastJet},
      {"A400", "", AircraftShape::Transport},  {"C17", "", AircraftShape::Transport},  {"C130", "", AircraftShape::Transport},
      {"GND", "C2", AircraftShape::Vehicle},   {"", "C1", AircraftShape::Vehicle},
      {"", "A3", AircraftShape::Narrow},       {"", "A5", AircraftShape::Wide},        {"", "A7", AircraftShape::Helicopter},
      {"", "", AircraftShape::Unknown},        {"ZZZZ", "", AircraftShape::Unknown},   {"ZZZZ", "A1", AircraftShape::Light},
  };
  int wrong = 0;
  for (const auto& c : cases) {
    if (aircraft_shape(c.type, c.category) != c.want) {
      ++wrong;
      printf("      '%s' '%s' gave shape %d\n", c.type, c.category, static_cast<int>(aircraft_shape(c.type, c.category)));
    }
  }
  check(wrong == 0, "aircraft types and categories map to the right outline");
  check(aircraft_shape(nullptr, nullptr) == AircraftShape::Unknown, "no type and no category is the plain dart");
  bool sound = true;
  for (int i = 1; i <= static_cast<int>(AircraftShape::Vehicle); ++i) {
    const AircraftShapeDef& def = aircraft_shape_def(static_cast<AircraftShape>(i));
    sound = sound && def.pieces != nullptr && def.count > 0;
    for (int p = 0; sound && p < def.count; ++p) sound = def.pieces[p].count >= 3 && def.pieces[p].count <= 10;
  }
  check(sound && aircraft_shape_def(AircraftShape::Unknown).count == 0, "every outline has pieces to draw");
  const char* body = "{\"ac\":[{\"hex\":\"406b11\",\"t\":\"EC35\",\"category\":\"A7\",\"lat\":51.0,\"lon\":-1.0}]}";
  std::vector<AircraftFix> fixes;
  check(feed_parse(body, strlen(body), &fixes).ok && fixes.size() == 1 && !strcmp(fixes[0].category, "A7"),
        "the feed's category is kept");
  {
    const char* mast = "{\"now\":1,\"ac\":[{\"hex\":\"424a71\",\"flight\":\"ID424A71\",\"r\":\"TWR\",\"t\":\"TWR\","
                       "\"category\":\"C3\",\"alt_baro\":800,\"lat\":57.17,\"lon\":-2.24},"
                       "{\"hex\":\"400001\",\"category\":\"C0\",\"alt_baro\":800,\"lat\":57.17,\"lon\":-2.24}]}";
    std::vector<AircraftFix> kept;
    check(feed_parse(mast, strlen(mast), &kept).ok && kept.size() == 1 && kept[0].hex == 0x400001,
          "a mast that broadcasts is not an aircraft; an unknown category still is");
  }
}

void test_local_feed() {
  char host[64], url[120];
  const char* why = "";
  check(feed_local_clean(" http://AdsbPi.Home.Lan:8080 ", host, sizeof host, &why) && !strcmp(host, "adsbpi.home.lan:8080"),
        "a receiver address is tidied: no http://, lower case");
  feed_local_url(host, url, sizeof url);
  check(!strcmp(url, "http://adsbpi.home.lan:8080/data/aircraft.json"), "and read at /data/aircraft.json");
  check(feed_local_clean("192.168.1.50/tar1090/data/aircraft.json", host, sizeof host, &why), "a whole path may be given");
  feed_local_url(host, url, sizeof url);
  check(!strcmp(url, "http://192.168.1.50/tar1090/data/aircraft.json"), "and is used as it stands");
  check(feed_local_clean("http://pi.lan:8080/", host, sizeof host, &why) && !strcmp(host, "pi.lan:8080"), "a bare trailing slash is dropped");
  check(!feed_local_clean("https://pi.lan", host, sizeof host, &why) && why[0] != '\0', "https receivers are refused, with a reason");
  check(!feed_local_clean("", host, sizeof host, &why) && !feed_local_clean("pi lan?x=1", host, sizeof host, &why),
        "nothing, or odd characters, are refused");

  std::string file;
  if (read_file("test/fixtures/readsb_local.json", &file)) {
    std::vector<AircraftFix> fixes;
    const FeedParseResult result = feed_parse(file.data(), file.size(), &fixes);
    check(result.ok && result.total == 9 && result.with_position == 8, "a receiver's aircraft.json is read like the feeds'");
    check(fabs(result.now_s - 1797151064.0) < 1, "its clock is in seconds");
    const AircraftFix* vkg = nullptr;
    const AircraftFix* mil = nullptr;
    for (const AircraftFix& f : fixes) {
      if (f.hex == 0x45D965) vkg = &f;
      if (f.hex == 0x43C6F1) mil = &f;
    }
    check(vkg && !strcmp(vkg->flight, "VKG314") && !strcmp(vkg->type, "A21N") && !strcmp(vkg->category, "A3") &&
          fabsf(vkg->track - 218) < 0.1f, "with the type, the category and a worked-out heading");
    check(mil && mil->military, "and the military flag when the receiver has the database");
    {
      std::vector<AircraftFix> all = fixes;
      feed_trim(&all, {52.0, 1.5}, 2000, 3);
      bool nearest = all.size() == 3;
      for (const AircraftFix& kept : all)
        for (const AircraftFix& any : fixes) {
          bool is_kept = false;
          for (const AircraftFix& k : all) is_kept |= k.hex == any.hex;
          if (!is_kept && geo::distance_nm({52.0, 1.5}, {any.lat, any.lon}) < geo::distance_nm({52.0, 1.5}, {kept.lat, kept.lon}))
            nearest = false;
        }
      check(nearest, "too many to hold: the nearest are kept");
    }
    feed_trim(&fixes, {52.0, 1.5}, 62);
    check(fixes.size() == 1 && fixes[0].hex == 0x43C6F1, "what lies beyond the radar's reach is dropped");
  } else printf("skip  readsb_local.json (not found)\n");

  // The receiver first; adsb.fi stands in when it stops answering.
  Settings st;
  st.feed = FeedChoice::Local;
  FeedPlan plan;
  check(plan.provider(st, 0) == FeedProvider::AdsbFi, "Local with no address reads adsb.fi");
  snprintf(st.local_host, sizeof st.local_host, "pi.lan:8080");
  check(plan.provider(st, 0) == FeedProvider::Local, "Local reads the receiver");
  st.poll_s = 2;
  check(plan.wait_ms(st, FeedProvider::Local) == 2000, "the receiver may be read every 2 s");
  check(plan.wait_ms(st, FeedProvider::AdsbFi) == 5000, "a public feed never faster than 5 s");
  st.poll_s = 5;
  plan.failed(st, FeedProvider::Local, 0, 1000);
  plan.failed(st, FeedProvider::Local, 0, 2000);
  check(plan.provider(st, 2500) == FeedProvider::Local, "two failures are not enough to leave it");
  plan.failed(st, FeedProvider::Local, 0, 3000);
  check(plan.provider(st, 3500) == FeedProvider::AdsbFi, "three move to adsb.fi");
  plan.succeeded(st, FeedProvider::AdsbFi);
  check(plan.provider(st, 60000) == FeedProvider::AdsbFi, "a good answer from adsb.fi does not end the stand-in");
  check(plan.provider(st, 3000 + 5 * 60 * 1000 + 1) == FeedProvider::Local, "after five minutes the receiver is tried again");
  plan.succeeded(st, FeedProvider::Local);
  check(plan.provider(st, 3000 + 5 * 60 * 1000 + 5000) == FeedProvider::Local, "and kept once it answers");
  check(feed_wide(FeedProvider::Local) == FeedProvider::AdsbFi && feed_wide(FeedProvider::AdsbLol) == FeedProvider::AdsbLol,
        "a search for one flight goes to the cloud, never the receiver");
  check(!strcmp(feed_provider_name(FeedProvider::Local), "local"), "the receiver is named 'local'");
}

void test_store() {
  AircraftStore store;
  const geo::LatLon home{51.28, -0.78};
  store.set_home(home);
  std::vector<AircraftFix> fixes;
  mock_traffic(home, 0, {}, &fixes);
  store.apply(fixes, 1000);
  check(store.all().size() == fixes.size(), "store keeps every aircraft");
  bool sorted = true;
  for (size_t i = 1; i < store.all().size(); ++i)
    if (store.all()[i - 1].dist_nm > store.all()[i].dist_nm) sorted = false;
  check(sorted, "store is sorted by distance");
  store.set_focus(0x400A17);
  for (int t = 2; t <= 20; t += 2) {
    fixes.clear();
    mock_traffic(home, t, {}, &fixes);
    store.apply(fixes, 1000 + t * 1000);
  }
  const Aircraft* baw = store.find(0x400A17);
  check(baw && baw->trail_len == 11, "tail grows one point a poll");
  check(store.focus_track().size() == 11, "focus track follows");
  if (baw) {
    const geo::LatLon later = baw->position_at(21000 + 10000);
    check(close_to(geo::distance_nm({baw->lat, baw->lon}, later), baw->gs * 10.3 / 3600.0, 0.05), "dead reckoning");
  }
  fixes.clear();
  store.apply(fixes, 21000 + 61000);
  check(store.all().empty(), "aircraft expire after a minute unseen");

  // Back from following a flight: nothing was read for ten minutes, and the
  // aircraft still listed must not join their old tails to where they are now.
  AircraftStore gap;
  gap.set_home(home);
  for (int t = 0; t <= 10; t += 2) {
    fixes.clear();
    mock_traffic(home, t, {}, &fixes);
    gap.apply(fixes, 1000 + t * 1000);
  }
  fixes.clear();
  mock_traffic(home, 610, {}, &fixes);
  gap.apply(fixes, 1000 + 610 * 1000);
  const Aircraft* back = gap.find(0x400A17);
  check(back && back->trail_len == 1, "a tail starts again after a long gap");
}

void test_alerts() {
  Settings st;
  st.al_mil_nm = 25;
  st.al_repeat_s = 0;
  AlertEngine engine;
  std::vector<Aircraft> list;
  Settings* using_settings = nullptr;
  // Each poll brings fresh positions unless a test says otherwise.
  bool fresh = true;
  auto evaluate = [&](uint32_t now) {
    if (fresh) for (Aircraft& ac : list) ac.fix_ms = now;
    return engine.evaluate(list, *using_settings, now);
  };
  auto make = [](uint32_t hex, float dist, bool mil, uint16_t squawk) {
    Aircraft ac;
    ac.hex = hex;
    ac.dist_nm = dist;
    ac.military = mil;
    ac.squawk = squawk;
    return ac;
  };
  using_settings = &st;
  list = {make(1, 10, true, 1234), make(2, 5, false, 2000)};
  AlertEvent e = evaluate(1000);
  check(e.kind == AlertKind::Military && !e.sound, "first poll is a silent seed");
  check(engine.active_hex() == 1, "seeded aircraft is still shown as active");

  list = {make(1, 10, true, 1234), make(3, 30, true, 1234)};
  e = evaluate(3000);
  check(e.kind == AlertKind::None, "outside the distance: no alert");
  list[1].dist_nm = 24.5f;
  e = evaluate(5000);
  check(e.kind == AlertKind::Military && e.hex == 3 && e.sound, "crossing the distance alerts with sound");
  e = evaluate(7000);
  check(e.kind == AlertKind::None, "once per aircraft");
  list[1].dist_nm = 26.5f;
  evaluate(9000);
  list[1].dist_nm = 24.9f;
  e = evaluate(11000);
  check(e.kind == AlertKind::None, "hysteresis: 26.5 nm is not yet outside 25");
  list[1].dist_nm = 26.5f;
  evaluate(11500);
  check(!engine.is_active(3), "the banner clears at the line, not the margin");
  list[1].dist_nm = 24.9f;
  e = evaluate(12000);
  check(e.kind == AlertKind::None && engine.is_active(3), "back inside the line: shown again, without the sound");
  fresh = false;
  e = evaluate(12000 + 25000);
  check(e.kind == AlertKind::None && engine.is_active(3), "a position 25 s old is still shown: patchy is not gone");
  e = evaluate(12000 + 50000);
  check(e.kind == AlertKind::None && engine.active_kind() == AlertKind::None, "a position 50 s old clears the banner");
  fresh = true;
  e = evaluate(12000 + 51000);
  check(e.kind == AlertKind::None && engine.is_active(3), "reporting again: shown, without the sound");
  list[1].dist_nm = 28.0f;
  evaluate(13000);
  list[1].dist_nm = 24.0f;
  e = evaluate(15000);
  check(e.kind == AlertKind::Military && e.hex == 3, "left and came back: alerts again");

  st.al_repeat_s = 300;
  e = evaluate(15000 + 4 * 60000);
  check(e.kind == AlertKind::None, "repeat: not before the interval");
  e = evaluate(15000 + 5 * 60000 + 1000);
  check(e.kind == AlertKind::Military, "repeat: after the interval");
  st.al_repeat_n = 2;
  e = evaluate(15000 + 11 * 60000);
  check(e.kind == AlertKind::Military, "repeat: the second of two");
  e = evaluate(15000 + 17 * 60000);
  check(e.kind == AlertKind::None, "repeat: no more than the number chosen");
  list[1].dist_nm = 28.0f;
  evaluate(15000 + 18 * 60000);
  list[1].dist_nm = 24.0f;
  e = evaluate(15000 + 19 * 60000);
  check(e.kind == AlertKind::Military, "repeat: a return alerts afresh");
  e = evaluate(15000 + 25 * 60000);
  check(e.kind == AlertKind::Military, "repeat: and its repeats start again");
  st.al_repeat_n = 0;
  for (int i = 0; i < 4; ++i) e = evaluate(15000 + (31 + 6 * i) * 60000);
  check(e.kind == AlertKind::Military, "repeat: no limit keeps going");
  // Not heard from for a while: nothing is shown, so nothing sounds, however
  // many repeats fall due. Heard again, the repeat that was owed comes.
  fresh = false;
  bool sounded = false;
  for (int i = 4; i < 7; ++i) sounded |= evaluate(15000 + (31 + 6 * i) * 60000).kind != AlertKind::None;
  check(!sounded && !engine.is_active(3), "repeat: silent while the position is stale and nothing is shown");
  fresh = true;
  e = evaluate(15000 + (31 + 6 * 7) * 60000);
  check(e.kind == AlertKind::Military && engine.is_active(3), "repeat: heard again, shown and sounded together");
  st.al_repeat_s = 0;
  st.al_repeat_n = 3;

  list.push_back(make(4, 80, false, 7700));
  e = evaluate(400000);
  check(e.kind == AlertKind::Emergency && e.hex == 4 && e.sound, "emergency squawk anywhere, ahead of military");
  check(engine.active_kind() == AlertKind::Emergency, "emergency leads the banner");
  e = evaluate(402000);
  check(e.kind == AlertKind::None, "emergency once per code");

  st.al_mil = false;
  st.al_emerg = false;
  evaluate(404000);
  check(engine.active_hex() == 0, "switched off: nothing active");

  st.al_mil = true;
  st.al_mil_nm = 0;
  engine.reseed();
  list = {make(9, 200, true, 1234)};
  evaluate(500000);
  list.push_back(make(10, 240, true, 1234));
  e = evaluate(502000);
  check(e.kind == AlertKind::Military && e.hex == 10, "\"anywhere on the radar\"");
}

void test_format() {
  char out[32];
  fmt::thousands(11200, out, sizeof out);
  check(!strcmp(out, "11,200"), "thousands");
  Aircraft ac;
  ac.alt_ft = 11234;
  fmt::flight_level(ac, Units::Aviation, out, sizeof out);
  check(!strcmp(out, "FL112"), "flight level");
  ac.alt_ft = 2340;
  fmt::flight_level(ac, Units::Aviation, out, sizeof out);
  check(!strcmp(out, "2,300 ft"), "low altitude in feet");
  fmt::distance(6.84f, Units::Aviation, out, sizeof out);
  check(!strcmp(out, "6.8 nm"), "short distance");
  fmt::distance(17.4f, Units::Metric, out, sizeof out);
  check(!strcmp(out, "32 km"), "metric distance");
  fmt::vertical(-1480, Units::Aviation, out, sizeof out);
  check(!strcmp(out, "-1,500"), "vertical speed");
  fmt::squawk(20, out, sizeof out);
  check(!strcmp(out, "0020"), "squawk keeps leading zeros");
}

void test_places() {
  // Settings from before there were places: the home becomes the first place.
  Settings old;
  old.has_home = true;
  old.home_lat = 52.1;
  old.home_lon = 0.9;
  places_make_sane(old);
  check(old.place == 0 && old.places[0].set && old.places[0].lat == 52.1 && old.has_home,
        "an old home becomes the first place");
  check(!strcmp(place_label(old, 0), "Home") && !strcmp(place_label(old, 1), "Not set"),
        "the first place is Home, an empty one is Not set");

  {
    // Each place has its own feed. Settings from before take the one there was.
    Settings fed;
    fed.feed = FeedChoice::Local;
    fed.places[0].set = true;
    fed.places[0].lat = 52.1;
    fed.places[0].lon = 1.0;
    places_make_sane(fed);
    check(fed.places[0].feed == static_cast<uint8_t>(FeedChoice::Local) && fed.feed == FeedChoice::Local,
          "a place saved without a feed takes the feed there was");
    check(fed.places[2].feed == static_cast<uint8_t>(FeedChoice::Automatic),
          "a place that is not set starts on Automatic");
    places_store(fed);
    fed.place = 1;
    places_apply(fed);
    fed.feed = FeedChoice::AdsbFi;
    places_store(fed);
    fed.place = 0;
    places_apply(fed);
    check(fed.feed == FeedChoice::Local, "back at the first place, its own feed");
    fed.place = 1;
    places_apply(fed);
    check(fed.feed == FeedChoice::AdsbFi, "and the second place keeps the one chosen there");
  }

  {
    // Clear empties the place in use and nothing else.
    Settings six;
    six.places[0] = {"Home", true, 52.1, 1.0};
    six.places[5] = {"Far", true, 57.5, -4.2};
    six.place = 5;
    places_make_sane(six);
    check(six.has_home && six.home_lat == 57.5 && !strcmp(place_label(six, 5), "Far"), "the sixth place is a place");
    place_clear(six);
    check(six.feed == FeedChoice::Automatic, "a cleared place is back on Automatic");
    check(!six.has_home && !six.places[5].set && !strcmp(place_label(six, 5), "Not set") && six.places[0].set,
          "clearing empties the place in use and leaves the others");
  }

  // The places win over a stale home, and the one in use is what the radar reads.
  Settings st;
  st.has_home = true;
  st.home_lat = 10;
  st.home_lon = 10;
  st.places[1].set = true;
  st.places[1].lat = 52.94;
  st.places[1].lon = 1.21;
  st.place = 1;
  places_make_sane(st);
  check(st.has_home && st.home_lat == 52.94 && st.home_lon == 1.21 && !st.places[0].set,
        "the place in use is the centre");
  check(!strcmp(place_label(st, 1), "Place 2"), "a place with no name still has a label");

  // Switching to a place that is not set leaves no centre; switching back restores it.
  st.place = 2;
  places_apply(st);
  check(!st.has_home, "a place that is not set gives no centre");
  st.home_lat = 57.5;
  st.home_lon = -4.0;
  st.has_home = true;
  places_store(st);
  st.place = 1;
  places_apply(st);
  check(st.home_lat == 52.94 && st.places[2].set && st.places[2].lat == 57.5,
        "an edit is kept with its own place");

  // Nonsense from flash is not a place.
  st.places[2].lat = 400;
  st.place = 9;
  places_make_sane(st);
  check(!st.places[2].set && st.place == 0 && !st.has_home, "a bad place and a bad choice are dropped");
}

void test_plain_text() {
  char out[32];
  plain_text(out, "N\xC3\xA1poli", 99);
  check(strcmp(out, "Napoli") == 0, "an accented letter becomes its plain one");
  plain_text(out, "Andr\xC3\xA1s So\xC3\xB3s", 99);
  check(strcmp(out, "Andras Soos") == 0, "a photographer's name reads without question marks");
  plain_text(out, "K\xC3\xB8" "benhavn Stra\xC3\x9F" "e \xC5\x81\xC3\xB3\x64\xC5\xBA", 99);
  check(strcmp(out, "Kobenhavn Strasse Lodz") == 0, "letters with no accent to drop have a plain form too");
  plain_text(out, "\xE6\x9D\xB1\xE4\xBA\xAC X", 99);
  check(strcmp(out, "?? X") == 0, "one question mark for each character with no plain form");
  char small[4];
  plain_text(small, "\xC3\x86\xC3\x86", 99);
  check(strcmp(small, "AEA") == 0, "never past the end of the buffer");
}

void test_route_frame() {
  const geo::LatLon lhr{51.4706, -0.46194}, jfk{40.6398, -73.7789}, syd{-33.9461, 151.1772}, edi{55.95, -3.3725};
  geo::LatLon mid;
  uint16_t range = 0;
  // On the route: the airports decide the frame, and both lie inside the ring.
  follow_route_frame(lhr, jfk, geo::destination(lhr, geo::bearing_deg(lhr, jfk), 900), &mid, &range);
  check(close_to(geo::distance_nm(mid, lhr), geo::distance_nm(mid, jfk), 1.0), "route frame: centred between the airports");
  check(range > geo::distance_nm(mid, lhr) && range < geo::distance_nm(mid, lhr) * 1.2, "route frame: both airports inside, with a margin");
  check(range % 100 == 0, "route frame: a tidy figure on a long route");
  // The longest routes still fit in the number.
  follow_route_frame(lhr, syd, lhr, &mid, &range);
  check(range > 4500 && range <= 9000, "route frame: London to Sydney");
  // A short hop is not drawn closer than the smallest map.
  follow_route_frame(lhr, {51.1481, -0.1903}, lhr, &mid, &range);
  check(range == 25, "route frame: never closer than 25 nm");
  // An aircraft far off the route on record widens the frame to keep it in.
  const geo::LatLon astray = geo::destination(lhr, 90, 600);
  follow_route_frame(lhr, edi, astray, &mid, &range);
  check(range > geo::distance_nm(mid, astray), "route frame: an aircraft off the route stays in view");
  // Both airports the same place: no division by nothing.
  follow_route_frame(lhr, lhr, lhr, &mid, &range);
  check(range == 25 && close_to(mid.lat, lhr.lat, 0.001), "route frame: one airport twice");
}

void test_rain() {
  // The tiles under a picture: close in, one or a few at the closest zoom; far
  // out, a wider zoom, and never more than three by three.
  const RainPlan near = rain_plan(51.28, -0.78, 13);
  check(near.zoom == kRainMaxZoom && near.nx <= 2 && near.ny <= 2, "close in: the closest zoom, a tile or two");
  const RainPlan wide = rain_plan(51.28, -0.78, 325);
  check(wide.zoom < kRainMaxZoom && wide.nx <= 3 && wide.ny <= 3 && wide.nx * wide.ny > 1, "far out: no more than nine tiles");
  const RainPlan world = rain_plan(51.28, -0.78, 3250);
  check(world.nx <= 3 && world.ny <= 3, "the widest map still fits in nine");
  // Home is inside the tiles planned for it, and a tile's corner is where it should be.
  double px = 0, py = 0;
  rain_locate(wide, 51.28, -0.78, &px, &py);
  check(px >= 0 && py >= 0 && px < wide.nx * kRainTile && py < wide.ny * kRainTile, "home falls inside its tiles");
  RainPlan one;
  one.zoom = 6; one.x0 = 31; one.y0 = 21; one.nx = 1; one.ny = 1;
  rain_locate(one, 0, 0, &px, &py);
  check(close_to(px, (32 - 31) * 256.0, 0.01) && close_to(py, (32 - 21) * 256.0, 0.01), "the equator and Greenwich are where tiles 32 meet");
  // Either side of the date line is one map.
  const RainPlan pacific = rain_plan(0, 179.9, 600);
  rain_locate(pacific, 0, -179.9, &px, &py);
  check(px >= 0 && px < pacific.nx * kRainTile, "a plan across the date line holds both sides");

  // The index: the newest frame, and nothing that is not RainViewer's own address.
  const char index[] = "{\"version\":\"2.0\",\"generated\":1797280826,\"host\":\"https://tilecache.rainviewer.com\","
                       "\"radar\":{\"past\":[{\"time\":1797280200,\"path\":\"/v2/radar/aaaa\"},"
                       "{\"time\":1797280800,\"path\":\"/v2/radar/27efde328d0d\"}],\"nowcast\":[]}}";
  const RainFrame frame = rain_parse_index(index, strlen(index));
  check(frame.found && frame.time == 1797280800 && !strcmp(frame.path, "/v2/radar/27efde328d0d"), "the index gives the newest frame");
  char url[200];
  rain_tile_url(frame, one, 0, 0, url, sizeof url);
  check(!strcmp(url, "https://tilecache.rainviewer.com/v2/radar/27efde328d0d/256/6/31/21/2/1_0.png"), "a tile's address");
  const char elsewhere[] = "{\"host\":\"https://example.com\",\"radar\":{\"past\":[{\"time\":5,\"path\":\"/x\"}]}}";
  check(!rain_parse_index(elsewhere, strlen(elsewhere)).found, "an index pointing somewhere else is refused");
  const char odd[] = "{\"host\":\"https://tilecache.rainviewer.com\",\"radar\":{\"past\":[{\"time\":5,\"path\":\"/x?y=1\"}]}}";
  check(!rain_parse_index(odd, strlen(odd)).found, "an odd path is refused");

  // The colours: faint sand is nothing, sand is light, blue darkens, warm is heavy.
  check(rain_level(0, 0, 0, 0) == 0 && rain_level(117, 112, 98, 52) == 0 && rain_level(182, 169, 126, 130) == 1 &&
        rain_level(108, 209, 235, 255) == 2 && rain_level(0, 105, 156, 255) == 3 && rain_level(255, 129, 0, 255) == 4 &&
        rain_level(255, 0, 255, 255) == 4, "a tile's colours become levels");

  // A whole tile: unpacked, every row filter undone, and put in its place in the map.
  RainPlan two;
  two.zoom = 6; two.x0 = 31; two.y0 = 21; two.nx = 2; two.ny = 1;
  RainMap map;
  check(rain_map_begin(&map, two), "a map for two tiles");
  check(rain_map_add(&map, 1, 0, kRainFixture, sizeof kRainFixture), "a tile is read");
  bool right = true;
  for (int y = 0; y < 256 && right; ++y)
    for (int x = 0; x < 256 && right; ++x) {
      const int want = x < 64 || y < 32 ? 0 : 1 + ((x / 48) + (y / 80)) % 4;
      right = rain_at(map, 256 + x, y) == want && rain_at(map, x, y) == 0;
    }
  check(right, "every pixel of it is the level it was drawn as");
  check(rain_at(map, -1, 0) == 0 && rain_at(map, 512, 0) == 0, "outside the map is dry");
  unsigned char broken[sizeof kRainFixture];
  memcpy(broken, kRainFixture, sizeof broken);
  broken[sizeof broken / 2] ^= 0x55;
  rain_map_add(&map, 0, 0, broken, sizeof broken);   // must not crash; what it reads does not matter
  check(!rain_map_add(&map, 0, 0, kRainFixture, 200), "half a tile is refused");
  check(!rain_map_add(&map, 0, 0, reinterpret_cast<const uint8_t*>("not a picture at all, just words"), 32), "words are refused");
  rain_map_free(&map);
}

}  // namespace

int selftest_run() {
  test_rain();
  test_plain_text();
  test_route_frame();
  test_places();
  test_geo();
  test_parser();
  test_lookup();
  test_feed_plan();
  test_photo();
  test_follow();
  test_symbols();
  test_local_feed();
  test_store();
  test_alerts();
  test_format();
  printf("%d checks, %d failed\n", s_checks, s_failed);
  return s_failed == 0 ? 0 : 1;
}
