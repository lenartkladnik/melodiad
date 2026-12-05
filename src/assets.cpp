/*
* storage_handler.cpp
*
* Copyright (C) 2026  Lenart Kladnik
* You may use, distribute and modify this code under the terms of the GPL license,
* see LICENSE file.
*
* For version information, see main.cpp
*/

#include <iostream>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <sys/stat.h>

#include "include/data.hpp"
#include "include/utils.hpp"

std::string base_path;
std::string base_path_external;
std::string base_path_external_prog;
std::string base_music_path;
std::string base_music_path_songs;
std::string base_music_path_playlists;

namespace assets {
  bool ensure_storage(std::string new_base_path) {
    base_path = new_base_path;

    if (!(base_path.back() == '/')) {
      base_path += '/';
    }

    base_music_path = base_path + "assets/";
    base_music_path_songs = base_music_path + "songs/";
    base_music_path_playlists = base_music_path + "playlists/";

    try {
      if (!(must_exist(base_path)))
        return false;

      mkdir(base_music_path);
      mkdir(base_music_path_songs);
      mkdir(base_music_path_playlists);
    } catch (const std::filesystem::filesystem_error& err) {
      throw std::runtime_error("Failed to check and create necessary directories '" + std::string(err.what()) + "'.");
    }

    return true;
  }

  void remove_playlist(int playlist_id) {
    // Try to remove all items that make up a playlist
    auto playlist_path = base_music_path_playlists + std::to_string(playlist_id);
    try {
      std::filesystem::remove(playlist_path + ".png");
    } catch (...) {}
  }

  std::vector<std::string> get_all_playlists() {
    std::vector<std::string> playlists;

    struct stat s;
    for (const auto& entry : std::filesystem::directory_iterator(base_music_path_playlists)) {
      auto path = entry.path();
      auto str_path = path.string();

      // First check that the path doesn't contain a dot, because the playlist files don't
      // have an extension. Then check that the path is a file and not a directory.
      if (path.filename().string().find(".") == std::string::npos && stat(str_path.c_str(), &s) == 0 && !(s.st_mode & S_IFDIR)) {
        auto u8 = path.stem().u8string();
        playlists.push_back(std::string(reinterpret_cast<const char*>(u8.c_str())));
      }
    }

    return playlists;
  }

  void create_new_playlist(int playlist_id, int song_id) {
    std::filesystem::copy(base_music_path_songs + std::to_string(song_id) + ".png", base_music_path_playlists + std::to_string(playlist_id) + ".png");
  }

  void remove_song(int id) {
    // Try to remove all items which make up a song
    std::vector<std::string> items = {"mp3", "png", "small.png"};
    for (const auto& item : items) {
      try {
        std::filesystem::remove(base_music_path_songs + std::to_string(id) + "." + item);
      } catch (...) {}
    }
  }

  /* awful:
  std::vector<int> search_all_songs(const std::string& query) {
    std::vector<std::pair<float, int>> scored_results;

    struct stat s;
    for (const auto& entry : std::filesystem::directory_iterator(base_music_path_songs)) {
      auto path = entry.path();
      auto str_path = path.string();

      // First check that the path contains the .title extensions, since it is one of the
      // extensions every song has. Then check that the path is a file and not a directory.
      if (path.filename().string().find(".title") != std::string::npos && stat(str_path.c_str(), &s) == 0 && !(s.st_mode & S_IFDIR)) {
        int id = -1;
        try {
          auto u8 = path.stem().u8string();
          id = std::stoi(std::string(reinterpret_cast<const char*>(u8.c_str())));
        } catch (const std::invalid_argument& e) {
          std::cerr << e.what() << std::endl;
          continue;
        } catch (const std::out_of_range& e) {
          std::cerr << e.what() << std::endl;
          continue;
        }

        if (id >= 0) {
          float score = matching_song(query, get_song_title(id), get_song_artist(id), MIN_MATCH_DIFF);
          if (score > 0.f)
            scored_results.emplace_back(score, id);
        }
      }
    }

    std::sort(scored_results.begin(), scored_results.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

    std::vector<int> results;
    results.reserve(scored_results.size());
    for (const auto& [_, id] : scored_results) {
      results.push_back(id);
    }

    return results;
  }
  */
}
