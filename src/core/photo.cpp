#include "photo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ArduinoJson.h>

#include "psram_alloc.h"

// stb_image, public domain (third_party/stb). JPEG only, from memory only.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_FAILURE_STRINGS
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "third_party/stb/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {

// Pictures are only ever fetched from here, whatever a reply says.
constexpr const char* IMAGE_HOST = "https://t.plnspttrs.net/";
// Their large thumbnail is 280 high and up to about 500 wide. Anything much
// bigger is not what was asked for and is not worth the memory.
constexpr int MAX_SIDE = 1600;

// ASCII only: the panel's fonts carry nothing else.
template <size_t N>
void copy_text(char (&dest)[N], const char* text) {
  size_t n = 0;
  for (; text != nullptr && text[n] != '\0' && n < N - 1; ++n) {
    const unsigned char c = static_cast<unsigned char>(text[n]);
    dest[n] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
  }
  dest[n] = '\0';
}

}  // namespace

void photo_api_url(uint32_t hex, char* out, size_t size) {
  snprintf(out, size, "https://api.planespotters.net/pub/photos/hex/%06x",
           static_cast<unsigned>(hex & 0xFFFFFF));
}

PhotoRef photo_parse(const char* body, size_t length) {
  PhotoRef ref;
  JsonDocument doc;
  if (deserializeJson(doc, body, length) != DeserializationError::Ok) {
    return ref;
  }
  JsonObjectConst photo = doc["photos"][0];
  if (photo.isNull()) {
    return ref;
  }
  // The large thumbnail fills the box; the small one is the fallback.
  const char* src = photo["thumbnail_large"]["src"] | "";
  if (src[0] == '\0') {
    src = photo["thumbnail"]["src"] | "";
  }
  if (strncmp(src, IMAGE_HOST, strlen(IMAGE_HOST)) != 0 || strlen(src) >= sizeof(ref.url)) {
    return ref;
  }
  snprintf(ref.url, sizeof(ref.url), "%s", src);
  copy_text(ref.photographer, photo["photographer"] | "");
  // Only ever their own site, and only when it fits whole: half a link is none.
  const char* link = photo["link"] | "";
  static const char SITE[] = "https://www.planespotters.net/";
  if (strncmp(link, SITE, sizeof(SITE) - 1) == 0 && strlen(link) < sizeof(ref.link)) {
    copy_text(ref.link, link);
  }
  ref.found = true;
  return ref;
}

bool photo_decode(const uint8_t* jpeg, size_t length, int box_w, int box_h, PhotoImage* out) {
  *out = PhotoImage();
  if (jpeg == nullptr || length < 4 || length > kPhotoMaxBytes || box_w <= 0 || box_h <= 0) {
    return false;
  }
  // The size first, so a picture that is not a thumbnail is refused before
  // any memory is spent on it.
  int w = 0, h = 0, channels = 0;
  if (!stbi_info_from_memory(jpeg, static_cast<int>(length), &w, &h, &channels) || w < 8 ||
      h < 8 || w > MAX_SIDE || h > MAX_SIDE) {
    return false;
  }
  uint8_t* rgb = stbi_load_from_memory(jpeg, static_cast<int>(length), &w, &h, &channels, 3);
  if (rgb == nullptr) {
    return false;
  }
  // The whole picture, as large as fits inside the box.
  const float fit_x = static_cast<float>(box_w) / w, fit_y = static_cast<float>(box_h) / h;
  const float scale = fit_x < fit_y ? fit_x : fit_y;
  int out_w = static_cast<int>(w * scale + 0.5f), out_h = static_cast<int>(h * scale + 0.5f);
  out_w = out_w < 1 ? 1 : out_w > box_w ? box_w : out_w;
  out_h = out_h < 1 ? 1 : out_h > box_h ? box_h : out_h;
  box_w = out_w;
  box_h = out_h;
  uint16_t* pixels =
      static_cast<uint16_t*>(psram_alloc(static_cast<size_t>(box_w) * box_h * sizeof(uint16_t)));
  if (pixels == nullptr) {
    stbi_image_free(rgb);
    return false;
  }

  // 16.16 fixed point, bilinear.
  const float left = 0, top = 0;
  const int32_t step = static_cast<int32_t>(65536.0f / scale);
  for (int y = 0; y < box_h; ++y) {
    int32_t fy = static_cast<int32_t>(top * 65536.0f) + y * step;
    if (fy < 0) fy = 0;
    int y0 = fy >> 16;
    if (y0 > h - 1) y0 = h - 1;
    const int y1 = y0 + 1 < h ? y0 + 1 : y0;
    const int32_t wy = (fy >> 8) & 0xFF;
    const uint8_t* row0 = rgb + static_cast<size_t>(y0) * w * 3;
    const uint8_t* row1 = rgb + static_cast<size_t>(y1) * w * 3;
    uint16_t* dest = pixels + static_cast<size_t>(y) * box_w;
    for (int x = 0; x < box_w; ++x) {
      int32_t fx = static_cast<int32_t>(left * 65536.0f) + x * step;
      if (fx < 0) fx = 0;
      int x0 = fx >> 16;
      if (x0 > w - 1) x0 = w - 1;
      const int x1 = x0 + 1 < w ? x0 + 1 : x0;
      const int32_t wx = (fx >> 8) & 0xFF;
      int32_t channel[3];
      for (int c = 0; c < 3; ++c) {
        const int32_t a = row0[x0 * 3 + c] * (256 - wx) + row0[x1 * 3 + c] * wx;
        const int32_t b = row1[x0 * 3 + c] * (256 - wx) + row1[x1 * 3 + c] * wx;
        channel[c] = (a * (256 - wy) + b * wy) >> 16;
      }
      dest[x] = static_cast<uint16_t>(((channel[0] & 0xF8) << 8) | ((channel[1] & 0xFC) << 3) |
                                      (channel[2] >> 3));
    }
  }
  stbi_image_free(rgb);

  out->pixels = pixels;
  out->width = box_w;
  out->height = box_h;
  return true;
}

void photo_credit(const PhotoRef& ref, char* out, size_t size) {
  if (ref.photographer[0] != '\0') {
    snprintf(out, size, "\xC2\xA9 %s \xC2\xB7 planespotters.net", ref.photographer);
  } else {
    snprintf(out, size, "planespotters.net");
  }
}

void photo_free(PhotoImage* image) {
  free(image->pixels);
  *image = PhotoImage();
}
