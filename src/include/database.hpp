#pragma once

#include <string>
#include <sqlite3.h>

extern sqlite3* db;

struct primary_key {};
struct unique {};
struct nullable {};

struct SongSettings {
  float volume_factor = 1.0; // volume in interval [0, 1]

  bool operator==(const SongSettings&) const = default;
};

struct Song {
  [[=primary_key{}]] int id;
  std::string title;
  std::string artist;
  std::string artwork;
  std::string thumbnail;
  std::string audio;
  SongSettings settings;

  Song(int id, std::string title, std::string artist, std::string artwork, std::string thumbnail, std::string audio, SongSettings settings);
  Song(std::string title, std::string artist, std::string artwork, std::string thumbnail, std::string audio, SongSettings settings);
  Song();

  bool operator==(const Song&) const = default;
};

struct PlaylistSettings {
  bool shuffle = true;
  bool loop = true;

  bool operator==(const PlaylistSettings&) const = default;
};

struct Playlist {
  [[=primary_key{}]] int id;
  [[=unique{}]] std::string name;
  std::vector<Song> songs;
  PlaylistSettings settings;

  Playlist(int id, std::string name, std::vector<Song> songs, PlaylistSettings settings);
  Playlist(std::string name, std::vector<Song> songs, PlaylistSettings settings);
  Playlist();

  bool operator==(const Playlist&) const = default;
};

struct UserSettings {
  bool dark_mode = false;
  bool enqueue_song_on_click = true; // when true; put the song in the queue when it is clicked
                                     // when false; play the song immediately (overriding the currently playing song) when it is clicked

  bool operator==(const UserSettings&) const = default;
};

struct User {
  [[=primary_key{}]] int id;
  std::string name;
  UserSettings settings;

  User(int id, std::string name, UserSettings settings);
  User(std::string name, UserSettings settings);
  User();

  bool operator==(const User&) const = default;
};

namespace database {
  bool init(std::string path);
  void cleanup();
  bool _open_db(std::string path);
  bool _close_db();

  template<typename T>
  int bind_one(sqlite3_stmt* stmt, int idx, const T& value) {
    if constexpr (std::is_convertible_v<T, std::string_view>) {
      std::string_view sv = value;
      return sqlite3_bind_text(stmt, idx, sv.data(), (int)sv.size(), SQLITE_TRANSIENT);
    } else if constexpr (std::is_integral_v<T>) {
      return sqlite3_bind_int64(stmt, idx, value);
    } else if constexpr (std::is_floating_point_v<T>) {
      return sqlite3_bind_double(stmt, idx, value);
    } else {
      static_assert(sizeof(T) == 0, "unsupported bind type");
    }
  }

  template<typename TFunc>
  std::vector<std::vector<std::string>> _run_sql_with_bind_func(sqlite3* db, std::string sql, TFunc bind_func) {
    sqlite3_stmt* stmt = nullptr;
    std::vector<std::vector<std::string>> result = {};

    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
      log("Failed to prepare sqlite query: '" + std::string(sqlite3_errmsg(db)) + "'.", ERROR);
      return result;
    }

    bind_func(stmt);

    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
      std::vector<std::string> column;
      for (int c = 0; c < sqlite3_column_count(stmt); c++) {
        column.push_back(std::string(reinterpret_cast<const char*>(sqlite3_column_text(stmt, c))));
      }
      result.push_back(column);
    }
    if (rc != SQLITE_DONE) {
      log("Failed to execute sqlite query: '" + std::string(sqlite3_errmsg(db)) + "'.", ERROR);
      // no need to exit since finalize still needs to run
    }

    sqlite3_finalize(stmt);

    return result;
  }

  template<typename... TArgs>
  std::vector<std::vector<std::string>> run_sql(sqlite3* db, std::string sql, const TArgs&... args) {
    size_t args_size = sizeof...(TArgs);
    auto bind_func = [&args..., args_size](sqlite3_stmt* stmt){
      if (args_size > 0) {
        int i = 1;
        ((bind_one(stmt, i++, args)), ...);
      }
    };

    return _run_sql_with_bind_func(db, sql, bind_func);
  }

  template<typename TIterable>
  std::vector<std::vector<std::string>> run_sql_range(sqlite3* db, std::string sql, TIterable iterable) {
    auto bind_func = [&iterable](sqlite3_stmt* stmt){
      for (int i = 1; const auto& each : iterable) {
        bind_one(stmt, i++, each);
      }
    };

    return _run_sql_with_bind_func(db, sql, bind_func);
  }

  inline std::vector<std::vector<std::string>> run_sql(sqlite3* db, std::string sql) {
    return _run_sql_with_bind_func(db, sql, [](sqlite3_stmt*){});
  }

  template<typename T>
  void create_table_from(sqlite3* db) {
    std::string sql = "CREATE TABLE IF NOT EXISTS ";
    sql += std::meta::identifier_of(^^T);
    sql += " (";

    constexpr auto ctx = std::meta::access_context::unchecked();
    constexpr auto size = std::meta::nonstatic_data_members_of(^^T, ctx).size();

    template for (unsigned i = 1; constexpr auto member : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
      sql += std::meta::identifier_of(member);
      sql += ' ';
      sql += sql_type<typename[:std::meta::type_of(member):]>();
      if (has_annotation<primary_key>(member)) {
        sql += " PRIMARY KEY";
      }
      if (!has_annotation<nullable>(member)) {
        sql += " NOT NULL";
      }
      if (has_annotation<unique>(member)) {
        sql += " UNIQUE";
      }
      sql += (i++ == size) ? ");" : ", ";
    }

    run_sql(db, sql);
  }

  template<typename T, typename TValue>
  void remove(sqlite3* db, TValue value, std::string field = "id") {
    std::string sql = "DELETE FROM ";
    sql += std::meta::identifier_of(^^T);
    sql += " WHERE " + field + " = ?;";

    auto parsed_value = (sql_type<TValue>() == "TEXT") ? "'" + general_to_string(value) + "'" : general_to_string(value);

    run_sql(db, sql, parsed_value);
  }

  template<typename T, typename TValue>
  std::vector<T> query_by(sqlite3* db, TValue value, std::string field = "id") {
    std::string sql = "SELECT * FROM ";
    sql += std::meta::identifier_of(^^T);
    sql += " WHERE " + field + " = ?;";

    auto parsed_value = (sql_type<TValue>() == "TEXT") ? "'" + general_to_string(value) + "'" : general_to_string(value);

    std::vector<T> result;
    for (const auto& each : run_sql(db, sql, parsed_value)) {
      constexpr size_t N = std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()).size();
      result.push_back(unpack_constructor<T, N>{}(each));
    }

    return result;
  }

  template<typename T>
  std::vector<T> query_all(sqlite3* db) {
    std::string sql = "SELECT * FROM ";
    sql += std::meta::identifier_of(^^T);
    sql += ";";

    std::vector<T> result;
    for (const auto& each : run_sql(db, sql)) {
      constexpr size_t N = std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()).size();
      result.push_back(unpack_constructor<T, N>{}(each));
    }

    return result;
  }

  template<typename T>
  int next_id(sqlite3* db) {
    int new_id = 0;
    for (const auto& each : query_all<T>(db)) {
      new_id = std::max(each.id, new_id);
    }
    return new_id;
  }

  template<typename TPrimaryKey, typename T>
  TPrimaryKey write(sqlite3* db, T object) {
    std::string sql = "INSERT OR REPLACE INTO ";
    sql += std::meta::identifier_of(^^T);
    sql += " (";

    constexpr auto ctx = std::meta::access_context::unchecked();
    constexpr auto size = std::meta::nonstatic_data_members_of(^^T, ctx).size();

    TPrimaryKey primary_key;
    std::vector<std::string> values;

    template for (unsigned i = 1; constexpr auto member : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx))) {
      sql += std::meta::identifier_of(member);
      sql += (i++ == size) ? ")" : ", ";
      int value_duplicate_instance = 0;

      if (has_annotation<unique>(member) && !has_annotation<::primary_key>(member)) {
        bool found_repeat = false;

        while (true) {
          for (const auto& each : query_all<T>(db)) {
            if (each.[:member:] == object.[:member:]) {
              if (sql_type<typename[:std::meta::type_of(member):]>() == "TEXT") {
                value_duplicate_instance++;
                found_repeat = true;
              } else {
                throw std::runtime_error("Non text argument '" + std::string(std::meta::identifier_of(member)) + "' failed unique constraint while writing.");
              }
            }
          }

          if (found_repeat) {
            found_repeat = false;
          } else {
            break;
          }
        }
      }

      std::string value = general_to_string(object.[:member:]);

      if (sql_type<typename[:std::meta::type_of(member):]>() == "TEXT") {
        value = "'" + value + ((value_duplicate_instance > 0) ? (" #" + std::to_string(value_duplicate_instance)) : "") + "'";
      } else if (value_duplicate_instance > 0) {
        throw std::runtime_error("Non text argument '" + std::string(std::meta::identifier_of(member)) + "' failed unique constraint while writing.");
      }

      if (has_annotation<::primary_key>(member)) {
        if (sql_type<typename[:std::meta::type_of(member):]>() == "TEXT") {
          if constexpr (std::is_same_v<TPrimaryKey, typename[:std::meta::type_of(^^value):]>) {
            primary_key = value;
          } else {
            throw std::invalid_argument("Actual primary key type doesn't match requested primary key type.");
          }
        } else {
          if constexpr (std::is_same_v<TPrimaryKey, typename[:std::meta::type_of(member):]>) {
            primary_key = object.[:member:];
          } else {
            throw std::invalid_argument("Actual primary key type doesn't match requested primary key type.");
          }
        }
      }

      values.push_back(value);
    }

    sql += " VALUES (";
    for (size_t i = 1; const auto& _ : values) {
      sql += "?"; // so it is sanitized by bind
      sql += (i++ == size) ? ");" : ", ";
    }

    run_sql_range(db, sql, values);

    return primary_key;
  }
}