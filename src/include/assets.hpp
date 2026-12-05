/*
* storage_handler.hpp
*
* Copyright (C) 2026  Lenart Kladnik
* You may use, distribute and modify this code under the terms of the GPL license,
* see LICENSE file.
*
* For version information, see main.cpp
*/

#pragma once

#include <string>
#include <vector>

extern std::string base_path;
extern std::string base_path_external;
extern std::string base_path_external_prog;
extern std::string base_music_path;
extern std::string base_music_path_songs;
extern std::string base_music_path_playlists;
extern const std::string path_counter_prefix;

namespace assets {
  bool ensure_storage(std::string new_base_path = "./");
  void remove_playlist(int playlist);
  void remove_song(int id);
  void create_new_playlist(int playlist_id, int song_id);
}
