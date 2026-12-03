#include <sqlite3.h>
#include <string>
#include <meta>

#include "include/utils.hpp"
#include "include/database.hpp"

sqlite3* db = nullptr;

Song::Song(int id) : id(id) {
  title = "Lorem ipsum";
  artist = "dolor sit amen";
  artwork = "/api/assets/songs/id.png";
  thumbnail = "/api/assets/songs/id.small.png";
  audio = "/api/assets/songs/id.mp3";
  settings = SongSettings();
};

Playlist::Playlist(int id) : id(id) {
  name = "Lorem ipsum";
  songs = {};
  settings = PlaylistSettings();
};

Playlist::Playlist(std::string name) : name(name) {
  id = 0;
  songs = {};
  settings = PlaylistSettings();
};

User::User(int id) : id(id) {
  name = "Lorem Ipsum";
  settings = UserSettings();
}

namespace database {
  template <typename T>
  constexpr std::string_view sql_type() {
    if constexpr (std::is_integral_v<T>) return "INTEGER";
    else if constexpr (std::is_floating_point_v<T>) return "REAL";
    else if constexpr (std::is_same_v<T, std::string>) return "TEXT";
    else if constexpr (std::is_same_v<T, bool>) return "BOOL";
    else return "TEXT"; // json
  }

  template<typename T>
  std::string create_table_from() {
    std::string sql = "CREATE TABLE IF NOT EXISTS ";
    sql += std::meta::identifier_of(^^T);
    sql += " (";

    constexpr auto ctx = std::meta::access_context::unchecked();
    constexpr auto size = std::meta::nonstatic_data_members_of(^^T, ctx).size();

    template for (unsigned i = 1; constexpr auto member : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
      sql += std::meta::identifier_of(member);
      sql += ' ';
      sql += sql_type<typename[:std::meta::type_of(member):]>();
      if (std::meta::identifier_of(member) == "id") {
        sql += " PRIMARY KEY NOT NULL";
      }
      sql += (i++ == size) ? ");" : ", ";
    }

    return sql;
  }

  template<typename T>
  std::string write_to_table(T object) {
    std::string sql = "INSERT INTO ";
    sql += std::meta::identifier_of(^^T);
    sql += " (";

    constexpr auto ctx = std::meta::access_context::unchecked();
    constexpr auto size = std::meta::nonstatic_data_members_of(^^T, ctx).size();

    std::vector<std::string> values;

    template for (unsigned i = 1; constexpr auto member : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
      sql += std::meta::identifier_of(member);
      sql += (i++ == size) ? ")" : ", ";

      std::string value = general_to_string(object.[:member:]);
      if (sql_type<typename[:std::meta::type_of(member):]>() == "TEXT") {
        value = "'" + value + "'";
      }

      values.push_back(value);
    }

    sql += " VALUES (";
    for (unsigned i = 1; const auto& value : values) {
      sql += value;
      sql += (i++ == size) ? ");" : ", ";
    }

    return sql;
  }

  bool init(std::string path) {
    if (!_open_db(path)) {
      return false;
    }

    std::println("{}", create_table_from<Song>());
    std::println("{}", write_to_table(Song(1)));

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

    return true;
  }

  bool _close_db() {
    if (sqlite3_close(db) != SQLITE_OK) {
      return false;
    }

    return true;
  }
}