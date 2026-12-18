#include "plain_text.h"

#include <stdint.h>

namespace {

// U+00C0 to U+017F: Latin-1 letters and Latin Extended-A.
const char* const kLatin[] = {
    "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E",
    "I", "I", "I", "I", "D", "N", "O", "O", "O", "O", "O", "x",
    "O", "U", "U", "U", "U", "Y", "Th", "ss", "a", "a", "a", "a",
    "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", "/", "o", "u", "u", "u",
    "u", "y", "th", "y", "A", "a", "A", "a", "A", "a", "C", "c",
    "C", "c", "C", "c", "C", "c", "D", "d", "D", "d", "E", "e",
    "E", "e", "E", "e", "E", "e", "E", "e", "G", "g", "G", "g",
    "G", "g", "G", "g", "H", "h", "H", "h", "I", "i", "I", "i",
    "I", "i", "I", "i", "I", "i", "IJ", "ij", "J", "j", "K", "k",
    "k", "L", "l", "L", "l", "L", "l", "L", "l", "L", "l", "N",
    "n", "N", "n", "N", "n", "n", "N", "n", "O", "o", "O", "o",
    "O", "o", "OE", "oe", "R", "r", "R", "r", "R", "r", "S", "s",
    "S", "s", "S", "s", "S", "s", "T", "t", "T", "t", "T", "t",
    "U", "u", "U", "u", "U", "u", "U", "u", "U", "u", "U", "u",
    "W", "w", "Y", "y", "Y", "Z", "z", "Z", "z", "Z", "z", "s"};

const char* plain_for(uint32_t cp) {
  if (cp >= 0xC0 && cp < 0x180) return kLatin[cp - 0xC0];
  switch (cp) {
    case 0xA0: return " ";
    case 0x2018: case 0x2019: case 0x2032: return "'";
    case 0x201C: case 0x201D: return "\"";
    case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: return "-";
    case 0x2026: return "...";
    case 0x218: case 0x21A: return cp == 0x218 ? "S" : "T";
    case 0x219: return "s";
    case 0x21B: return "t";
    default: return "?";
  }
}

}  // namespace

size_t plain_text(char* dest, size_t size, const char* text, size_t length) {
  size_t n = 0;
  if (size == 0) return 0;
  for (size_t i = 0; text != nullptr && i < length && text[i] != '\0' && n < size - 1;) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c < 0x80) {
      dest[n++] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
      ++i;
      continue;
    }
    // One whole character, however many bytes it took.
    const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    uint32_t cp = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : more == 1 ? c & 0x1F : 0xFFFD;
    ++i;
    for (int k = 0; k < more && i < length && (static_cast<unsigned char>(text[i]) & 0xC0) == 0x80; ++k, ++i) {
      cp = (cp << 6) | (static_cast<unsigned char>(text[i]) & 0x3F);
    }
    // A combining accent after a plain letter: the letter is already there.
    if (cp >= 0x300 && cp < 0x370) continue;
    for (const char* p = plain_for(cp); *p != '\0' && n < size - 1; ++p) dest[n++] = *p;
  }
  dest[n] = '\0';
  return n;
}
