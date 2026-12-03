#include <sqlite3.h>
#include <string>

#include "include/utils.hpp"
#include "include/database.hpp"

sqlite3* users_db = nullptr;
sqlite3* songs_db = nullptr;
sqlite3* playlists_db = nullptr;

UserSettings::UserSettings(bool dark_mode)
  : dark_mode(dark_mode) {}

User::User(int id, std::string name, UserSettings settings)
  : id(id), name(name), settings(settings) {}

namespace database {
  bool open_dbs(std::string path) {
    std::string base_path = path;
    if (!(base_path.back() == '/')) {
      base_path += '/';
    }

    mkdir(base_path + "db");

    if (sqlite3_open((base_path + "db/users.db").c_str(), &users_db) != SQLITE_OK) {
      return false;
    }

    if (sqlite3_open((base_path + "db/songs.db").c_str(), &songs_db) != SQLITE_OK) {
      return false;
    }

    if (sqlite3_open((base_path + "db/playlists.db").c_str(), &songs_db) != SQLITE_OK) {
      return false;
    }

    return true;
  }

  bool close_dbs() {
    if (sqlite3_close(users_db) != SQLITE_OK) {
      return false;
    }

    if (sqlite3_close(songs_db) != SQLITE_OK) {
      return false;
    }

    if (sqlite3_close(playlists_db) != SQLITE_OK) {
      return false;
    }

    return true;
  }
}