#pragma once

#include <string>

struct SongSettings {
  float volume_unit_interval = 1.0; // volume in interval [0, 1]
};

struct Song {
  int id;
  std::string title;
  std::string artist;
  std::string artwork;
  std::string thumbnail;
  std::string audio;
  SongSettings settings;

  Song(int id);
};

struct PlaylistSettings {
  bool shuffle = true;
  bool loop = true;
};

struct Playlist {
  int id;
  std::string name;
  std::vector<Song> songs;
  PlaylistSettings settings;

  Playlist(int id);
  Playlist(std::string name);
};

struct UserSettings {
  bool dark_mode = false;
  bool enqueue_song_on_click = true; // when true; put the song in the queue when it is clicked
                                     // when false; play the song immediately (overriding the currently playing song) when it is clicked
};

struct User {
  int id;
  std::string name;
  UserSettings settings;

  User(int id);
};

namespace database {
  bool init(std::string path);
  void cleanup();
  bool _open_db(std::string path);
  bool _close_db();
}