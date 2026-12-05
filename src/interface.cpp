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

void remove_playlist(int playlist_id) {
  database::remove<Playlist>(db, playlist_id);
  return assets::remove_playlist(playlist_id);
}

void remove_from_playlist(int playlist_id, int song_id) {
  auto playlist = database::query_by<Playlist>(db, playlist_id)[0];
  std::vector<Song> songs;
  for (const auto& song : playlist.songs) {
    if (song.id != song_id) {
      songs.push_back(song);
    }
  }
  playlist.songs = songs;
  database::write<int>(db, playlist);
}

void remove_song(int song_id) {
  database::remove<Song>(db, song_id);

  // Remove the song from all playlists
  for (const auto& playlist : database::query_all<Playlist>(db)) {
    remove_from_playlist(playlist.id, song_id);
  }

  return assets::remove_song(song_id);
}

size_t get_next_available_song_id() {
  return database::next_id<Song>(db);
}

bool exists_playlist(int playlist_id) {
  return !database::query_by<Playlist>(db, playlist_id).empty();
}

bool exists_song(int song_id) {
  return !database::query_by<Song>(db, song_id).empty();  
}

int create_new_playlist(int song_id) {
  int id = database::write<int>(db, Playlist("New playlist", {database::query_by<Song>(db, song_id)[0]}, PlaylistSettings()));
  assets::create_new_playlist(id, song_id);

  return id;
}

std::string rename_playlist(int playlist_id, std::string new_playlist_name) {
  auto playlist = database::query_by<Playlist>(db, playlist_id)[0];
  playlist.name = new_playlist_name;
  database::write<int>(db, playlist);

  return database::query_by<Playlist>(db, playlist_id)[0].name;
}

void add_to_playlist(int playlist_id, int song_id) {
  auto playlist = database::query_by<Playlist>(db, playlist_id)[0];
  playlist.songs.push_back(database::query_by<Song>(db, song_id)[0]);
  database::write<int>(db, playlist);
}

std::string get_song_title(int song_id) {
  return database::query_by<Song>(db, song_id)[0].title;
}

std::string get_song_artist(int song_id) {
  return database::query_by<Song>(db, song_id)[0].artist;
}

std::vector<int> get_all_playlists() {
  std::vector<int> r;
  for (const auto& each : database::query_all<Playlist>(db)) {
    r.push_back(each.id);
  }
  return r;
}

std::vector<int> get_playlist(int playlist_id) {
  std::vector<int> r;
  for (const auto& each : database::query_by<Playlist>(db, playlist_id)[0].songs) {
    r.push_back(each.id);
  }
  return r;
}

std::vector<int> search_all_songs(const std::string& query) {
  std::string normal_query = normalize(query);
  int ceiling = 1;

  std::vector<std::pair<int, int>> score_match_pairs;
  for (const auto& each : database::query_all<Song>(db)) {
    int score = std::max(DamerauLevenshtein(query, normalize(each.title)), DamerauLevenshtein(query, normalize(each.artist)));
    if (score < ceiling) {
      score_match_pairs.push_back({score, each.id});
    }
  }

  std::sort(score_match_pairs.begin(), score_match_pairs.end(), [](std::pair<int, int> a, std::pair<int, int> b) {
    return a.first < b.first;
  });

  std::vector<int> result;
  for (const auto& each : score_match_pairs) {
    result.push_back(each.second);
  }

  return result;
}