#pragma once

#include <ArduinoJson.h>
#include <string.h>

constexpr size_t SourceCount = 4;

enum Action : uint8_t {
  Source1, Source2, Source3, Source4,
  VolumeDown, Previous, PlayPause, Next, VolumeUp, NoAction
};

struct SourceStatus {
  // Keep more characters than the narrowest source-label glyphs can fit in a row.
  char name[64];
  char connection[16];
  char audio[8];
  bool selected;
};

enum class SourceIcon { Play, Pause, Disconnected };

inline SourceIcon sourceIcon(const SourceStatus &source, bool online) {
  if (!online) return SourceIcon::Disconnected;
  if (strcmp(source.audio, "Started") == 0) return SourceIcon::Play;
  if (strcmp(source.connection, "Connected") == 0) return SourceIcon::Pause;
  return SourceIcon::Disconnected;
}

inline const char *commandPath(Action action) {
  static const char *const paths[] = {
    "/select?source_id=0", "/select?source_id=1",
    "/select?source_id=2", "/select?source_id=3",
    "/voldown", "/prevtrack", "/playpause", "/nextrack", "/volup"
  };
  static_assert(sizeof(paths) / sizeof(paths[0]) == NoAction, "Missing command route");
  return action < NoAction ? paths[action] : nullptr;
}

inline bool parseSources(const char *body, SourceStatus (&sources)[SourceCount]) {
  ArduinoJson::JsonDocument doc;
  if (ArduinoJson::deserializeJson(doc, body)) return false;
  auto array = doc.as<ArduinoJson::JsonArrayConst>();
  if (array.size() != SourceCount) return false;

  SourceStatus parsed[SourceCount]{};
  size_t index = 0;
  for (auto item : array) {
    const char *name = item["name"].as<const char *>();
    const char *connection = item["connection_state"].as<const char *>();
    const char *audio = item["audio_state"].as<const char *>();
    const char *selected = item["selected"].as<const char *>();
    if (!name || !connection || !audio || !selected ||
        (strcmp(selected, "true") != 0 && strcmp(selected, "false") != 0)) {
      return false;
    }

    auto &source = parsed[index++];
    // The source-label fonts are ASCII; keep one placeholder per non-ASCII character.
    size_t width = 0;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(name);
         *p && width < sizeof(source.name) - 1; ++p) {
      if ((*p & 0xC0) == 0x80) continue;
      source.name[width++] = *p >= 32 && *p <= 126 ? *p : '?';
    }
    snprintf(source.connection, sizeof(source.connection), "%s", connection);
    snprintf(source.audio, sizeof(source.audio), "%s", audio);
    source.selected = strcmp(selected, "true") == 0;
  }
  memcpy(sources, parsed, sizeof(parsed));
  return true;
}
