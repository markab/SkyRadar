#include "lookup.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <ArduinoJson.h>

namespace {

// ASCII only: the panel's fonts carry nothing else.
template <size_t N>
void copy_text(char (&dest)[N], const char* text) {
  dest[0] = '\0';
  if (text == nullptr) {
    return;
  }
  size_t n = 0;
  for (; text[n] != '\0' && n < N - 1; ++n) {
    const unsigned char c = static_cast<unsigned char>(text[n]);
    dest[n] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
  }
  dest[n] = '\0';
}

// A callsign as it goes in an address: letters and digits only.
bool clean_callsign(const char* flight, char* out, size_t size) {
  size_t n = 0;
  for (; flight != nullptr && *flight != '\0' && n + 1 < size; ++flight) {
    if (isalnum(static_cast<unsigned char>(*flight))) {
      out[n++] = static_cast<char>(toupper(static_cast<unsigned char>(*flight)));
    }
  }
  out[n] = '\0';
  return n >= 3;
}

template <size_t C, size_t N>
void read_airport(JsonObjectConst airport, char (&code)[C], char (&name)[N]) {
  const char* iata = airport["iata_code"] | "";
  copy_text(code, iata[0] != '\0' ? iata : (airport["icao_code"] | ""));
  const char* town = airport["municipality"] | "";
  copy_text(name, town[0] != '\0' ? town : (airport["name"] | ""));
}

}  // namespace

bool lookup_url_aircraft(uint32_t hex, const char* flight, char* out, size_t size) {
  char callsign[12];
  if (clean_callsign(flight, callsign, sizeof(callsign))) {
    snprintf(out, size, "https://api.adsbdb.com/v0/aircraft/%06x?callsign=%s",
             static_cast<unsigned>(hex & 0xFFFFFF), callsign);
  } else {
    snprintf(out, size, "https://api.adsbdb.com/v0/aircraft/%06x",
             static_cast<unsigned>(hex & 0xFFFFFF));
  }
  return true;
}

bool lookup_url_callsign(const char* flight, char* out, size_t size) {
  char callsign[12];
  if (!clean_callsign(flight, callsign, sizeof(callsign))) {
    return false;
  }
  snprintf(out, size, "https://api.adsbdb.com/v0/callsign/%s", callsign);
  return true;
}

LookupInfo lookup_parse(const char* body, size_t length) {
  LookupInfo info;
  info.state = LookupInfo::kNotFound;

  JsonDocument doc;
  if (deserializeJson(doc, body, length) != DeserializationError::Ok) {
    return info;
  }
  // An unknown aircraft answers {"response":"unknown aircraft"}: a string.
  JsonObjectConst response = doc["response"];
  if (response.isNull()) {
    return info;
  }

  JsonObjectConst aircraft = response["aircraft"];
  JsonObjectConst route = response["flightroute"];
  if (!aircraft.isNull()) {
    const char* maker = aircraft["manufacturer"] | "";
    const char* type = aircraft["type"] | "";
    char name[sizeof(info.type_name)];
    // "Airbus A320-214". Some types already start with the maker's name.
    if (maker[0] != '\0' && strncmp(type, maker, strlen(maker)) != 0) {
      snprintf(name, sizeof(name), "%s %s", maker, type);
    } else {
      snprintf(name, sizeof(name), "%s", type);
    }
    copy_text(info.type_name, name);
    copy_text(info.operator_name, aircraft["registered_owner"] | "");
  }
  if (!route.isNull()) {
    // The airline flying this flight, over the airframe's registered owner.
    const char* airline = route["airline"]["name"] | "";
    if (airline[0] != '\0') {
      copy_text(info.operator_name, airline);
    }
    read_airport(route["origin"], info.from_code, info.from_name);
    read_airport(route["destination"], info.to_code, info.to_name);
    copy_text(info.callsign_icao, route["callsign_icao"] | "");
    JsonVariantConst lat = route["origin"]["latitude"], lon = route["origin"]["longitude"];
    if (lat.is<double>() && lon.is<double>()) {
      info.has_from = true;
      info.from_lat = lat.as<float>();
      info.from_lon = lon.as<float>();
    }
    lat = route["destination"]["latitude"];
    lon = route["destination"]["longitude"];
    if (lat.is<double>() && lon.is<double>()) {
      info.has_to = true;
      info.to_lat = lat.as<float>();
      info.to_lon = lon.as<float>();
    }
  }
  if (info.operator_name[0] != '\0' || info.type_name[0] != '\0' || info.from_code[0] != '\0') {
    info.state = LookupInfo::kReady;
  }
  return info;
}
