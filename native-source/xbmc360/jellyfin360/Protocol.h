// Jellyfin360 native client additions. GPL-2.0-or-later.
#pragma once
#include <string>
#include <vector>

namespace JF360 {
struct Config { std::string bridge, key, server, username; };
struct Item {
  std::string label, path, thumb, plot, title, runtime, id, type, backdrop,resume,rating,genres,credits,series,episodeTitle;
  bool folder;
  int year, season, episode, playcount;
};
bool ParseConfig(const std::string& xml, Config& result, std::string& error);
bool ParseDirectory(const std::string& xml, const Config& config,
                    std::vector<Item>& items, std::string& error);
std::string Redact(const std::string& value);
std::string Encode(const std::string& value);
std::string SuggestBridge(const std::string& server);
std::string SetupBody(const Config& config, const std::string& pairing, const std::string& password);
std::string Query(const std::string& url, const std::string& name);
std::string ListingUrl(const Config& config, const std::string& path);
std::string EventUrl(const Config& config, const std::string& session,
                     const std::string& state, double seconds, bool paused);
}
