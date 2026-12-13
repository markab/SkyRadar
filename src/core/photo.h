// A photograph of the aircraft that is open, from planespotters.net.
//
// Three steps, all here and all free of Arduino so the simulator runs them
// too: ask their API which photograph they have for an airframe, fetch that
// JPEG, and turn it into pixels the size of the box on the detail screen.
//
// Their pictures belong to the photographers. Each is shown with the
// photographer's name and the site's, is fetched only when an aircraft is
// opened, and is kept in memory only while that aircraft is on the screen.

#pragma once

#include <stddef.h>
#include <stdint.h>

// What the API says about an airframe's photograph.
struct PhotoRef {
  bool found = false;
  char url[160] = "";          // the JPEG, always on their own image host
  char photographer[48] = "";
  char link[128] = "";         // the photograph's own page on planespotters.net
};

// A decoded photograph, whole, scaled to fit inside its box.
struct PhotoImage {
  uint16_t* pixels = nullptr;  // RGB565, width * height; photo_free() releases it
  int width = 0;
  int height = 0;
  char credit[80] = "";        // "(c) Name" with the real sign, as their terms ask
  char link[128] = "";         // the page to link back to; shown as a QR code
};

// The address that asks for an airframe's photograph.
void photo_api_url(uint32_t hex, char* out, size_t size);

// Reads the API's reply. `found` is false when there is no photograph, when
// the reply is not understood, or when the picture is not on their image host.
PhotoRef photo_parse(const char* body, size_t length);

// Decodes a JPEG (baseline or progressive) and scales the whole picture to fit
// inside a box of `box_w` by `box_h`. Nothing is cut off: the picture is the
// photographer's, and is shown as they framed it. False when it cannot be decoded,
// is implausibly large, or there is no memory; `out` is then left empty.
bool photo_decode(const uint8_t* jpeg, size_t length, int box_w, int box_h, PhotoImage* out);

void photo_free(PhotoImage* image);

// The line shown over the picture, in the form planespotters.net's terms give:
// the copyright sign and the photographer's name, then the site.
void photo_credit(const PhotoRef& ref, char* out, size_t size);

// The largest JPEG worth fetching. Their large thumbnail is about 15 KB.
static constexpr size_t kPhotoMaxBytes = 200 * 1024;
