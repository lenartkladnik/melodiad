#include <string>
#include <vector>
#include <filesystem>

#include "include/utils.hpp"
#include "include/assets.hpp"
#include "include/database.hpp"

std::string get_songs_path() {
  return base_music_path_songs;
}

std::string get_assets_path() {
  return base_music_path;
}

bool ensure_storage(std::string new_base_path) {
  if (!std::filesystem::exists(new_base_path)) {
    return false;
  }
  
  if (!(new_base_path.back() == '/')) {
    new_base_path += '/';
  }
  new_base_path += "data/";

  mkdir(new_base_path);
  
  return assets::ensure_storage(new_base_path) && database::init(new_base_path);
}

void cleanup_storage() {
  database::cleanup();
  cleanup();
}

void remove_playlist(std::string playlist_name) {
  database::remove<Playlist>(db, playlist_name, "name");
  return assets::remove_playlist(playlist_name);
}

void remove_song(int song_id) {
  database::remove<Song>(db, song_id);
  return assets::remove_song(song_id);
}

size_t get_next_available_song_id() {
  return database::next_id<Song>(db);
}

bool exists_playlist(std::string playlist_name) {
  return !database::query_by<Playlist>(db, playlist_name, "name").empty();
}

bool exists_song(int song_id) {
  return !database::query_by<Song>(db, song_id).empty();  
}

int create_new_playlist(int song_id) {
  int id = database::write<int>(db, Playlist("New playlist", {database::query_by<Song>(db, song_id)}, PlaylistSettings()));
  assets::create_new_playlist(id, song_id);

  return id;
}

std::string rename_playlist(std::string old_playlist_name, std::string new_playlist_name) {
  return assets::rename_playlist(old_playlist_name, new_playlist_name);  
}

void add_to_playlist(std::string playlist_name, int song_id) {
  return assets::add_to_playlist(playlist_name, song_id);
}

void remove_from_playlist(std::string playlist_name, int song_id) {
  return assets::remove_from_playlist(playlist_name, song_id);
}

std::string construct_song_path(int song_id) {
  return assets::construct_song_path(song_id);
}

std::string get_song_title(int song_id) {
  return assets::get_song_title(song_id);  
}

std::string get_song_artist(int song_id) {
  return assets::get_song_title(song_id);
}

std::vector<std::string> get_all_playlists() {
  return assets::get_all_playlists();
}

std::vector<int> get_playlist(const std::string& playlist_name) {
  return assets::get_playlist(playlist_name);
}

std::vector<int> search_all_songs(const std::string& query) {
  return assets::search_all_songs(query);  
}