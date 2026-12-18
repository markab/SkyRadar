// Text from the feeds, made fit for the panel's fonts.
//
// The fonts carry ASCII only. Names arrive in UTF-8 ("Nápoli", "András Soós"),
// and an accented letter is two bytes there: copied byte by byte it showed as
// "N??poli". Here each character is read whole and an accented Latin letter
// becomes its plain one; what has no plain form becomes a single '?'.

#pragma once

#include <stddef.h>

// Copies at most `length` bytes of `text` into `dest` (of `size` bytes, always
// terminated). Returns the number of characters written.
size_t plain_text(char* dest, size_t size, const char* text, size_t length);

template <size_t N>
size_t plain_text(char (&dest)[N], const char* text, size_t length) {
  return plain_text(dest, N, text, length);
}
