#include <sqlite3.h>
#include <string>
#include <meta>

#include "include/utils.hpp"
#include "include/database.hpp"
#include "include/debugging.hpp"

sqlite3* db = nullptr;

Song::Song(int id, std::string title, std::string artist, std::string artwork, std::string thumbnail, std::string audio, SongSettings settings)
  : id(id), title(title), artist(artist), artwork(artwork), thumbnail(thumbnail), audio(audio), settings(settings) {}

Song::Song(std::string title, std::string artist, std::string artwork, std::string thumbnail, std::string audio, SongSettings settings)
  : title(title), artist(artist), artwork(artwork), thumbnail(thumbnail), audio(audio), settings(settings) {
  id = database::next_id<Song>(db);
}

Song::Song() {
  id = -1;
  title = "";
  artist = "";
  artwork = "";
  thumbnail = "";
  audio = "";
  settings = SongSettings();
}

Playlist::Playlist(int id, std::string name, std::vector<Song> songs, PlaylistSettings settings)
  : id(id), name(name), songs(songs), settings(settings) {}

Playlist::Playlist(std::string name, std::vector<Song> songs, PlaylistSettings settings)
  : name(name), songs(songs), settings(settings) {
  id = database::next_id<Playlist>(db);
}

Playlist::Playlist() {
  id = -1;
  name = "";
  songs = {};
  settings = PlaylistSettings();
}

User::User(int id, std::string name, UserSettings settings)
  : id(id), name(name), settings(settings) {}

User::User(std::string name, UserSettings settings)
  : name(name), settings(settings) {
  id = database::next_id<User>(db);
}

User::User() {
  id = -1;
  name = "";
  settings = UserSettings();
}

namespace database {
  bool init(std::string path) {
    if (!_open_db(path)) {
      return false;
    }

    return true;
  }

  void cleanup() {
    _close_db();
  }

  bool _open_db(std::string path) {
    std::string base_path = path;
    if (!(base_path.back() == '/')) {
      base_path += '/';
    }

    mkdir(base_path + "db");

    if (sqlite3_open((base_path + "db/melodia.db").c_str(), &db) != SQLITE_OK) {
      return false;
    }

    create_table_from<User>(db);
    create_table_from<Song>(db);
    create_table_from<Playlist>(db);

    return true;
  }

  bool _close_db() {
    if (sqlite3_close(db) != SQLITE_OK) {
      return false;
    }

    return true;
  }
}