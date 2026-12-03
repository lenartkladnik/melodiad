#pragma once

#include <string>

class UserSettings {
public:
  bool dark_mode;

  UserSettings(bool dark_mode = false);
};

class User {
public:
  int id;
  std::string name;
  UserSettings settings;

  User(int id, std::string name, UserSettings settings);
};

namespace database {
  bool open_dbs(std::string path);
  bool close_dbs();
}