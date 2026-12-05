/*
* utils.cpp
*
* Copyright (C) 2026  Lenart Kladnik
* You may use, distribute and modify this code under the terms of the GPL license,
* see LICENSE file.
*
* For version information, see main.cpp
*/

#include <string>
#include <cctype>
#include <print>
#include <filesystem>
#include <unordered_map>
#include <algorithm>

#include "include/data.hpp"
#include "include/interface.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION

// Disable warnings produced by external libs
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include "../external/lib/stb/stb_image.h"
#include "../external/lib/stb_image_resize/stb_image_resize2.h"
#include "../external/lib/stb/stb_image_write.h"

#pragma GCC diagnostic pop // Enable all warnings

#include "../external/lib/unicodelib.h"
#include "../external/lib/unicodelib_encodings.h"

#ifdef _WIN32
  #define POPEN _popen
  #define PCLOSE _pclose
#else
  #define POPEN popen
  #define PCLOSE pclose
#endif

const std::string path_counter_prefix = "#";

void log(const std::string msg, const LogType type) {
  std::string log_string = "";

  switch (type) {
    case INFO:
      log_string += "info";
      break;
    case WARN:
      log_string += "warning";
      break;
    case ERROR:
      log_string += "error";
      break;
    case REQUEST:
      log_string += "request";
    default:
      break;
  }

  log_string += " [";

  std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm tm{};
  #ifdef _WIN32
    localtime_s(&tm, &now);
  #else
    localtime_r(&now, &tm);
  #endif
  char time_buf[64];
  std::strftime(time_buf, sizeof(time_buf), "%d/%b/%Y:%H:%M:%S %z", &tm);

  log_string += time_buf;

  log_string += "] ";
  log_string += msg;

  std::println("{}", log_string);
}

void log_request(const httplib::Request& req) {
  log(req.method + req.path + " from " + req.remote_addr + ":" + std::to_string(req.remote_port), REQUEST);

  auto user_agent = req.get_header_value("User-Agent");
  if (!user_agent.empty())
    log("  User-Agent: " + user_agent, REQUEST);

  for (const auto& [key, value] : req.params)
    log("  param " + key + " = '" + value + "'", REQUEST);
}

// Source - https://stackoverflow.com/a/478960
// Posted by waqas, modified by community. See post 'Timeline' for change history
// Retrieved 2026-03-28, License - CC BY-SA 4.0
std::string exec(const char* cmd) {
  std::println("[Info] Executing '{}'.", cmd);

  std::array<char, 128> buffer;
  std::string result;
  std::unique_ptr<FILE, int(*)(FILE*)> pipe(POPEN(cmd, "r"), PCLOSE);
  if (!pipe) {
    throw std::runtime_error("popen() failed!");
  }
  while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe.get()) != nullptr) {
    result += buffer.data();
  }
  return result;
}

// ==============================================================================

struct StbiFree { void operator()(unsigned char* p) const { stbi_image_free(p); } };

bool resize_image(std::string path, std::string output, size_t target_size_x, size_t target_size_y) {
  int w, h, channels;
  std::unique_ptr<unsigned char, StbiFree> data(
      stbi_load(path.c_str(), &w, &h, &channels, 0));

  if (!data)
    throw std::runtime_error("Failed to decode image from " + path + ": " + stbi_failure_reason());

  stbir_pixel_layout layout;
  switch (channels) {
    case 1: layout = STBIR_1CHANNEL; break;
    case 2: layout = STBIR_2CHANNEL; break;
    case 3: layout = STBIR_RGB; break;
    case 4: layout = STBIR_RGBA; break;
    default:
      throw std::runtime_error("Unsupported channel count for cover art image.");
  }

  std::vector<unsigned char> resized(target_size_x * target_size_y * channels);

  stbir_resize(
    data.get(), w, h, 0,
    resized.data(), target_size_x, target_size_y, 0,
    layout, STBIR_TYPE_UINT8, STBIR_EDGE_CLAMP, STBIR_FILTER_DEFAULT);

  if (!stbi_write_png(output.c_str(), target_size_x, target_size_y, channels,
                      resized.data(), target_size_x * channels))
    throw std::runtime_error("Failed to write resized image.");

  return true;
}

bool is_string_valid_name(const std::string& s) {
  if (s.empty()) return false;

  // Invalid character list from: https://stackoverflow.com/questions/4814040/allowed-characters-in-filename
  return std::count_if(s.begin(), s.end(), [](unsigned char c){ return (
    c == '\0' ||
    c == '\\' ||
    c == '/'  ||
    c == ':'  ||
    c == '*'  ||
    c == '?'  ||
    c == '"'  ||
    c == '<'  ||
    c == '>'  ||
    c == '|'  ||
    c == '.'
  );}) == 0;
}

void mkdir(std::string path) {
  if (!std::filesystem::exists(path))
    std::filesystem::create_directory(path);
}

bool must_exist(std::string path) {
  if (!std::filesystem::exists(path)) {
    throw std::runtime_error("Path not found '" + path + "'.");
  }
  return true;
}

std::string get_stem(std::string path) {
  return std::filesystem::path(path).stem().string();
}

std::string insert_in_stem(std::string path, std::string s) {
  size_t insert_at = path.size();

  auto last_dot = path.find_last_of('.');
  if (last_dot != std::string::npos && last_dot > path.find_last_of('/')) { // Has extension
    insert_at = last_dot;
  }

  return path.insert(insert_at, s);
}

std::string get_next_available_path(std::string path) {
  if (!std::filesystem::exists(path))
    return path;

  int i = 1;
  std::string new_path;
  do {
    new_path = insert_in_stem(path, path_counter_prefix + std::to_string(i));
    i++;
  } while (std::filesystem::exists(new_path));

  return new_path;
}

std::string stripNonAlphaNum(const std::string& str) {
  std::string result;
  for (char ch : str) {
    if (std::isalnum(ch) || ch == ' ') {
      result += ch;
    }
  }
  return result;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c);});
    return s;
}

bool isSubstring(const std::string& s1, const std::string& s2) {
  return s1.find(s2) != std::string::npos || s2.find(s1) != std::string::npos;
}

// From: https://stackoverflow.com/a/43914385
int OptimalStringAlignmentDistance(std::string p_string1, std::string p_string2) {
    int l_string_length1 = p_string1.length();
    int l_string_length2 = p_string2.length();
    int d[l_string_length1+1][l_string_length2+1];

    int i;
    int j;
    int l_cost;

    for (i = 0;i <= l_string_length1;i++)
    {
        d[i][0] = i;
    }
    for(j = 0; j<= l_string_length2; j++)
    {
        d[0][j] = j;
    }
    for (i = 1;i <= l_string_length1;i++)
    {
        for(j = 1; j<= l_string_length2; j++)
        {
            if( p_string1[i-1] == p_string2[j-1] )
            {
                l_cost = 0;
            }
            else
            {
                l_cost = 1;
            }
            d[i][j] = std::min(
            d[i-1][j] + 1,                  // delete
            std::min(d[i][j-1] + 1,         // insert
            d[i-1][j-1] + l_cost)           // substitution
            );
            if( (i > 1) &&
            (j > 1) &&
            (p_string1[i-1] == p_string2[j-2]) &&
            (p_string1[i-2] == p_string2[j-1])
            )
            {
            d[i][j] = std::min(
            d[i][j],
             d[i-2][j-2] + l_cost   // transposition
            );
            }
        }
    }
    return d[l_string_length1][l_string_length2];
 }

float strings_match(std::string s1, std::string s2, int threshold) {
  std::transform(s1.begin(), s1.end(), s1.begin(), [](unsigned char c){ return std::tolower(c);});
  std::transform(s2.begin(), s2.end(), s2.begin(), [](unsigned char c){ return std::tolower(c);});

  if (isSubstring(s1, s2))
    return 1.f;

  auto dist = std::min(OptimalStringAlignmentDistance(s1, s2), OptimalStringAlignmentDistance(s2, s1));
  if (dist <= threshold)
    return 1.f - dist / threshold; // The score is based on the distance -> smaller distance = smaller the score

  return 0.f;
}

float chunks_match(const std::string& full_string, const std::string& small_string, int chunk_size) {
  if (chunk_size <= 0 || full_string.size() < static_cast<size_t>(chunk_size))
    return 0.f;

  for (size_t i = 0; i + chunk_size <= full_string.size(); i++) {
    std::string chunk = full_string.substr(i, chunk_size);
    return strings_match(small_string, chunk, 0);
  }

  return 0.f;
}

float matching_song(std::string query, std::string song_title, std::string song_artist, size_t threshold) {
  // matching returns a score out of 1 of how good the match is 0 being the worst and 1 being the best

  if (query.empty()) return 1.f; // Show all results if no query is inputted

  auto query_split = split_string(query, ' ');
  auto artist_split = split_string(song_artist, ' ');
  auto title_split = split_string(song_title, ' ');

  const float penalty = 1.f;

  float score = 0.f;
  float temporary_best_score = 0.f;

  // Check each word in the query against each word
  // in the string and sum the score this prioritizes
  // the closest match
  for (auto query_part : query_split) {
    for (auto part : title_split) {
      float match_score = strings_match(query_part, part, threshold);

      if (match_score > temporary_best_score) {
        temporary_best_score = match_score;
      }
    }

    // Skip artist check if it is already at the max score
    if (temporary_best_score != 1.f) {
      for (auto part : artist_split) {
        float match_score = strings_match(query_part, part, threshold);

        if (match_score > temporary_best_score) {
          temporary_best_score = match_score;
        }
      }
    }

    if (temporary_best_score > 0.f) {
      score += temporary_best_score;
    } else {
      score -= penalty; // Penalize if a word is not a match
    }

    temporary_best_score = 0.f;
  }

  // Get the score into the 0 to 1 range
  float normal_score = score / (query_split.size());

  return normal_score;
}

std::string escape_csv(const std::string& s) {
  std::string result = s;
  size_t pos = 0;
  while ((pos = result.find('"', pos)) != std::string::npos) {
    result.replace(pos, 1, "\"\"");
    pos += 2;
  }
  return result;
}

std::string title_string(const std::string& s) {
  std::string result;
  bool next_upper = true;

  for (auto c : s) {
    if (next_upper) {
      c = std::toupper(c);
      next_upper = false;
    }

    if (c == ' ') {
      next_upper = true;
    }

    result += c;
  }

  return result;
}

// From: https://stackoverflow.com/a/17708801
std::string url_encode(const std::string &value) {
  std::ostringstream escaped;
  escaped.fill('0');
  escaped << std::hex;

  for (std::string::const_iterator i = value.begin(), n = value.end(); i != n; ++i) {
    std::string::value_type c = (*i);

    // Keep alphanumeric and other accepted characters intact
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      escaped << c;
      continue;
    }

    // Any other characters are percent-encoded
    escaped << std::uppercase;
    escaped << '%' << std::setw(2) << int((unsigned char) c);
    escaped << std::nouppercase;
  }

  return escaped.str();
}


// Source: https://stackoverflow.com/a/10741694/22037168
int DamerauLevenshtein(const std::string& s, const std::string& t) {
  int n = s.size();
  int m = t.size();

  std::vector<std::vector<int>> d(s.length() + 1, std::vector<int>(t.length() + 1));

  int d1;
  int d2;
  int d3;
  int cost;
  for(int i=0;i<=n;i++) {
    for(int j=0;j<=m;j++) {
      if(s[i+1]==t[j+1])
        cost=0;
      else
        cost=1;
      d1=d[i][j+1]+1;
      d2=d[i+1][j]+1;
      d3=d[i][j]+cost;
      d[i+1][j+1]=std::min(d1,std::min(d2,d3));
      if(i>0 && j>0 && s[i]==t[j-1] && s[i-1]==t[j] ) {
        d[i+1][j+1]=std::min(d[i+1][j+1],d[i-1][j-1]+cost);
      }
    }
  }
  return d[n+1][m+1]; 
}

std::string accent_fold(const std::string& s) {
  // accent_map courtesy of https://github.com/aristus/accent-folding
  std::unordered_map<std::string, std::string> accent_map = {{"ẚ", "a"},{"Á", "a"},{"á", "a"},{"À", "a"},{"à", "a"},{"Ă", "a"},{"ă", "a"},{"Ắ", "a"},{"ắ", "a"},{"Ằ", "a"},{"ằ", "a"},{"Ẵ", "a"},{"ẵ", "a"},{"Ẳ", "a"},{"ẳ", "a"},{"Â", "a"},{"â", "a"},{"Ấ", "a"},{"ấ", "a"},{"Ầ", "a"},{"ầ", "a"},{"Ẫ", "a"},{"ẫ", "a"},{"Ẩ", "a"},{"ẩ", "a"},{"Ǎ", "a"},{"ǎ", "a"},{"Å", "a"},{"å", "a"},{"Ǻ", "a"},{"ǻ", "a"},{"Ä", "a"},{"ä", "a"},{"Ǟ", "a"},{"ǟ", "a"},{"Ã", "a"},{"ã", "a"},{"Ȧ", "a"},{"ȧ", "a"},{"Ǡ", "a"},{"ǡ", "a"},{"Ą", "a"},{"ą", "a"},{"Ā", "a"},{"ā", "a"},{"Ả", "a"},{"ả", "a"},{"Ȁ", "a"},{"ȁ", "a"},{"Ȃ", "a"},{"ȃ", "a"},{"Ạ", "a"},{"ạ", "a"},{"Ặ", "a"},{"ặ", "a"},{"Ậ", "a"},{"ậ", "a"},{"Ḁ", "a"},{"ḁ", "a"},{"Ⱥ", "a"},{"ⱥ", "a"},{"Ǽ", "a"},{"ǽ", "a"},{"Ǣ", "a"},{"ǣ", "a"},{"Ḃ", "b"},{"ḃ", "b"},{"Ḅ", "b"},{"ḅ", "b"},{"Ḇ", "b"},{"ḇ", "b"},{"Ƀ", "b"},{"ƀ", "b"},{"ᵬ", "b"},{"Ɓ", "b"},{"ɓ", "b"},{"Ƃ", "b"},{"ƃ", "b"},{"Ć", "c"},{"ć", "c"},{"Ĉ", "c"},{"ĉ", "c"},{"Č", "c"},{"č", "c"},{"Ċ", "c"},{"ċ", "c"},{"Ç", "c"},{"ç", "c"},{"Ḉ", "c"},{"ḉ", "c"},{"Ȼ", "c"},{"ȼ", "c"},{"Ƈ", "c"},{"ƈ", "c"},{"ɕ", "c"},{"Ď", "d"},{"ď", "d"},{"Ḋ", "d"},{"ḋ", "d"},{"Ḑ", "d"},{"ḑ", "d"},{"Ḍ", "d"},{"ḍ", "d"},{"Ḓ", "d"},{"ḓ", "d"},{"Ḏ", "d"},{"ḏ", "d"},{"Đ", "d"},{"đ", "d"},{"ᵭ", "d"},{"Ɖ", "d"},{"ɖ", "d"},{"Ɗ", "d"},{"ɗ", "d"},{"Ƌ", "d"},{"ƌ", "d"},{"ȡ", "d"},{"ð", "d"},{"É", "e"},{"Ə", "e"},{"Ǝ", "e"},{"ǝ", "e"},{"é", "e"},{"È", "e"},{"è", "e"},{"Ĕ", "e"},{"ĕ", "e"},{"Ê", "e"},{"ê", "e"},{"Ế", "e"},{"ế", "e"},{"Ề", "e"},{"ề", "e"},{"Ễ", "e"},{"ễ", "e"},{"Ể", "e"},{"ể", "e"},{"Ě", "e"},{"ě", "e"},{"Ë", "e"},{"ë", "e"},{"Ẽ", "e"},{"ẽ", "e"},{"Ė", "e"},{"ė", "e"},{"Ȩ", "e"},{"ȩ", "e"},{"Ḝ", "e"},{"ḝ", "e"},{"Ę", "e"},{"ę", "e"},{"Ē", "e"},{"ē", "e"},{"Ḗ", "e"},{"ḗ", "e"},{"Ḕ", "e"},{"ḕ", "e"},{"Ẻ", "e"},{"ẻ", "e"},{"Ȅ", "e"},{"ȅ", "e"},{"Ȇ", "e"},{"ȇ", "e"},{"Ẹ", "e"},{"ẹ", "e"},{"Ệ", "e"},{"ệ", "e"},{"Ḙ", "e"},{"ḙ", "e"},{"Ḛ", "e"},{"ḛ", "e"},{"Ɇ", "e"},{"ɇ", "e"},{"ɚ", "e"},{"ɝ", "e"},{"Ḟ", "f"},{"ḟ", "f"},{"ᵮ", "f"},{"Ƒ", "f"},{"ƒ", "f"},{"Ǵ", "g"},{"ǵ", "g"},{"Ğ", "g"},{"ğ", "g"},{"Ĝ", "g"},{"ĝ", "g"},{"Ǧ", "g"},{"ǧ", "g"},{"Ġ", "g"},{"ġ", "g"},{"Ģ", "g"},{"ģ", "g"},{"Ḡ", "g"},{"ḡ", "g"},{"Ǥ", "g"},{"ǥ", "g"},{"Ɠ", "g"},{"ɠ", "g"},{"Ĥ", "h"},{"ĥ", "h"},{"Ȟ", "h"},{"ȟ", "h"},{"Ḧ", "h"},{"ḧ", "h"},{"Ḣ", "h"},{"ḣ", "h"},{"Ḩ", "h"},{"ḩ", "h"},{"Ḥ", "h"},{"ḥ", "h"},{"Ḫ", "h"},{"ḫ", "h"},{"H", "h"},{"̱", "h"},{"ẖ", "h"},{"Ħ", "h"},{"ħ", "h"},{"Ⱨ", "h"},{"ⱨ", "h"},{"Í", "i"},{"í", "i"},{"Ì", "i"},{"ì", "i"},{"Ĭ", "i"},{"ĭ", "i"},{"Î", "i"},{"î", "i"},{"Ǐ", "i"},{"ǐ", "i"},{"Ï", "i"},{"ï", "i"},{"Ḯ", "i"},{"ḯ", "i"},{"Ĩ", "i"},{"ĩ", "i"},{"İ", "i"},{"i", "i"},{"Į", "i"},{"į", "i"},{"Ī", "i"},{"ī", "i"},{"Ỉ", "i"},{"ỉ", "i"},{"Ȉ", "i"},{"ȉ", "i"},{"Ȋ", "i"},{"ȋ", "i"},{"Ị", "i"},{"ị", "i"},{"Ḭ", "i"},{"ḭ", "i"},{"I", "i"},{"ı", "i"},{"Ɨ", "i"},{"ɨ", "i"},{"Ĵ", "j"},{"ĵ", "j"},{"J", "j"},{"̌", "j"},{"ǰ", "j"},{"ȷ", "j"},{"Ɉ", "j"},{"ɉ", "j"},{"ʝ", "j"},{"ɟ", "j"},{"ʄ", "j"},{"Ḱ", "k"},{"ḱ", "k"},{"Ǩ", "k"},{"ǩ", "k"},{"Ķ", "k"},{"ķ", "k"},{"Ḳ", "k"},{"ḳ", "k"},{"Ḵ", "k"},{"ḵ", "k"},{"Ƙ", "k"},{"ƙ", "k"},{"Ⱪ", "k"},{"ⱪ", "k"},{"Ĺ", "a"},{"ĺ", "l"},{"Ľ", "l"},{"ľ", "l"},{"Ļ", "l"},{"ļ", "l"},{"Ḷ", "l"},{"ḷ", "l"},{"Ḹ", "l"},{"ḹ", "l"},{"Ḽ", "l"},{"ḽ", "l"},{"Ḻ", "l"},{"ḻ", "l"},{"Ł", "l"},{"ł", "l"},{"̣", "l"},{"Ŀ", "l"},{"ŀ", "l"},{"Ƚ", "l"},{"ƚ", "l"},{"Ⱡ", "l"},{"ⱡ", "l"},{"Ɫ", "l"},{"ɫ", "l"},{"ɬ", "l"},{"ɭ", "l"},{"ȴ", "l"},{"Ḿ", "m"},{"ḿ", "m"},{"Ṁ", "m"},{"ṁ", "m"},{"Ṃ", "m"},{"ṃ", "m"},{"ɱ", "m"},{"Ń", "n"},{"ń", "n"},{"Ǹ", "n"},{"ǹ", "n"},{"Ň", "n"},{"ň", "n"},{"Ñ", "n"},{"ñ", "n"},{"Ṅ", "n"},{"ṅ", "n"},{"Ņ", "n"},{"ņ", "n"},{"Ṇ", "n"},{"ṇ", "n"},{"Ṋ", "n"},{"ṋ", "n"},{"Ṉ", "n"},{"ṉ", "n"},{"Ɲ", "n"},{"ɲ", "n"},{"Ƞ", "n"},{"ƞ", "n"},{"ɳ", "n"},{"ȵ", "n"},{"N", "n"},{"̈", "t"},{"n", "n"},{"Ó", "o"},{"ó", "o"},{"Ò", "o"},{"ò", "o"},{"Ŏ", "o"},{"ŏ", "o"},{"Ô", "o"},{"ô", "o"},{"Ố", "o"},{"ố", "o"},{"Ồ", "o"},{"ồ", "o"},{"Ỗ", "o"},{"ỗ", "o"},{"Ổ", "o"},{"ổ", "o"},{"Ǒ", "o"},{"ǒ", "o"},{"Ö", "o"},{"ö", "o"},{"Ȫ", "o"},{"ȫ", "o"},{"Ő", "o"},{"ő", "o"},{"Õ", "o"},{"õ", "o"},{"Ṍ", "o"},{"ṍ", "o"},{"Ṏ", "o"},{"ṏ", "o"},{"Ȭ", "o"},{"ȭ", "o"},{"Ȯ", "o"},{"ȯ", "o"},{"Ȱ", "o"},{"ȱ", "o"},{"Ø", "o"},{"ø", "o"},{"Ǿ", "o"},{"ǿ", "o"},{"Ǫ", "o"},{"ǫ", "o"},{"Ǭ", "o"},{"ǭ", "o"},{"Ō", "o"},{"ō", "o"},{"Ṓ", "o"},{"ṓ", "o"},{"Ṑ", "o"},{"��", "o"},{"Ỏ", "o"},{"ỏ", "o"},{"Ȍ", "o"},{"ȍ", "o"},{"Ȏ", "o"},{"ȏ", "o"},{"Ơ", "o"},{"ơ", "o"},{"Ớ", "o"},{"ớ", "o"},{"Ờ", "o"},{"ờ", "o"},{"Ỡ", "o"},{"ỡ", "o"},{"Ở", "o"},{"ở", "o"},{"Ợ", "o"},{"ợ", "o"},{"Ọ", "o"},{"ọ", "o"},{"Ộ", "o"},{"ộ", "o"},{"Ɵ", "o"},{"ɵ", "o"},{"Ṕ", "p"},{"ṕ", "p"},{"Ṗ", "p"},{"ṗ", "p"},{"Ᵽ", "p"},{"Ƥ", "p"},{"ƥ", "p"},{"P", "p"},{"̃", "p"},{"p", "p"},{"ʠ", "q"},{"Ɋ", "q"},{"ɋ", "q"},{"Ŕ", "r"},{"ŕ", "r"},{"Ř", "r"},{"ř", "r"},{"Ṙ", "r"},{"ṙ", "r"},{"Ŗ", "r"},{"ŗ", "r"},{"Ȑ", "r"},{"ȑ", "r"},{"Ȓ", "r"},{"ȓ", "r"},{"Ṛ", "r"},{"ṛ", "r"},{"Ṝ", "r"},{"ṝ", "r"},{"Ṟ", "r"},{"ṟ", "r"},{"Ɍ", "r"},{"ɍ", "r"},{"ᵲ", "r"},{"ɼ", "r"},{"Ɽ", "r"},{"ɽ", "r"},{"ɾ", "r"},{"ᵳ", "r"},{"ß", "s"},{"Ś", "s"},{"ś", "s"},{"Ṥ", "s"},{"ṥ", "s"},{"Ŝ", "s"},{"ŝ", "s"},{"Š", "s"},{"š", "s"},{"Ṧ", "s"},{"ṧ", "s"},{"Ṡ", "s"},{"ṡ", "s"},{"ẛ", "s"},{"Ş", "s"},{"ş", "s"},{"Ṣ", "s"},{"ṣ", "s"},{"Ṩ", "s"},{"ṩ", "s"},{"Ș", "s"},{"ș", "s"},{"ʂ", "s"},{"S", "s"},{"̩", "s"},{"s", "s"},{"Þ", "t"},{"þ", "t"},{"Ť", "t"},{"ť", "t"},{"T", "t"},{"ẗ", "t"},{"Ṫ", "t"},{"ṫ", "t"},{"Ţ", "t"},{"ţ", "t"},{"Ṭ", "t"},{"ṭ", "t"},{"Ț", "t"},{"ț", "t"},{"Ṱ", "t"},{"ṱ", "t"},{"Ṯ", "t"},{"ṯ", "t"},{"Ŧ", "t"},{"ŧ", "t"},{"Ⱦ", "t"},{"ⱦ", "t"},{"ᵵ", "t"},{"ƫ", "t"},{"Ƭ", "t"},{"ƭ", "t"},{"Ʈ", "t"},{"ʈ", "t"},{"ȶ", "t"},{"Ú", "u"},{"ú", "u"},{"Ù", "u"},{"ù", "u"},{"Ŭ", "u"},{"ŭ", "u"},{"Û", "u"},{"û", "u"},{"Ǔ", "u"},{"ǔ", "u"},{"Ů", "u"},{"ů", "u"},{"Ü", "u"},{"ü", "u"},{"Ǘ", "u"},{"ǘ", "u"},{"Ǜ", "u"},{"ǜ", "u"},{"Ǚ", "u"},{"ǚ", "u"},{"Ǖ", "u"},{"ǖ", "u"},{"Ű", "u"},{"ű", "u"},{"Ũ", "u"},{"ũ", "u"},{"Ṹ", "u"},{"ṹ", "u"},{"Ų", "u"},{"ų", "u"},{"Ū", "u"},{"ū", "u"},{"Ṻ", "u"},{"ṻ", "u"},{"Ủ", "u"},{"ủ", "u"},{"Ȕ", "u"},{"ȕ", "u"},{"Ȗ", "u"},{"ȗ", "u"},{"Ư", "u"},{"ư", "u"},{"Ứ", "u"},{"ứ", "u"},{"Ừ", "u"},{"ừ", "u"},{"Ữ", "u"},{"ữ", "u"},{"Ử", "u"},{"ử", "u"},{"Ự", "u"},{"ự", "u"},{"Ụ", "u"},{"ụ", "u"},{"Ṳ", "u"},{"ṳ", "u"},{"Ṷ", "u"},{"ṷ", "u"},{"Ṵ", "u"},{"ṵ", "u"},{"Ʉ", "u"},{"ʉ", "u"},{"Ṽ", "v"},{"ṽ", "v"},{"Ṿ", "v"},{"ṿ", "v"},{"Ʋ", "v"},{"ʋ", "v"},{"Ẃ", "w"},{"ẃ", "w"},{"Ẁ", "w"},{"ẁ", "w"},{"Ŵ", "w"},{"ŵ", "w"},{"W", "w"},{"̊", "y"},{"ẘ", "w"},{"Ẅ", "w"},{"ẅ", "w"},{"Ẇ", "w"},{"ẇ", "w"},{"Ẉ", "w"},{"ẉ", "w"},{"Ẍ", "x"},{"ẍ", "x"},{"Ẋ", "x"},{"ẋ", "x"},{"Ý", "y"},{"ý", "y"},{"Ỳ", "y"},{"ỳ", "y"},{"Ŷ", "y"},{"ŷ", "y"},{"Y", "y"},{"ẙ", "y"},{"Ÿ", "y"},{"ÿ", "y"},{"Ỹ", "y"},{"ỹ", "y"},{"Ẏ", "y"},{"ẏ", "y"},{"Ȳ", "y"},{"ȳ", "y"},{"Ỷ", "y"},{"ỷ", "y"},{"Ỵ", "y"},{"ỵ", "y"},{"ʏ", "y"},{"Ɏ", "y"},{"ɏ", "y"},{"Ƴ", "y"},{"ƴ", "y"},{"Ź", "z"},{"ź", "z"},{"Ẑ", "z"},{"ẑ", "z"},{"Ž", "z"},{"ž", "z"},{"Ż", "z"},{"ż", "z"},{"Ẓ", "z"},{"ẓ", "z"},{"Ẕ", "z"},{"ẕ", "z"},{"Ƶ", "z"},{"ƶ", "z"},{"Ȥ", "z"},{"ȥ", "z"},{"ʐ", "z"},{"ʑ", "z"},{"Ⱬ", "z"},{"ⱬ", "z"},{"Ǯ", "z"},{"ǯ", "z"},{"ƺ", "z"},{"２", "2"},{"６", "6"},{"Ｂ", "B"},{"Ｆ", "F"},{"Ｊ", "J"},{"Ｎ", "N"},{"Ｒ", "R"},{"Ｖ", "V"},{"Ｚ", "Z"},{"ｂ", "b"},{"ｆ", "f"},{"ｊ", "j"},{"ｎ", "n"},{"ｒ", "r"},{"ｖ", "v"},{"ｚ", "z"},{"１", "1"},{"５", "5"},{"９", "9"},{"Ａ", "A"},{"Ｅ", "E"},{"Ｉ", "I"},{"Ｍ", "M"},{"Ｑ", "Q"},{"Ｕ", "U"},{"Ｙ", "Y"},{"ａ", "a"},{"ｅ", "e"},{"ｉ", "i"},{"ｍ", "m"},{"ｑ", "q"},{"ｕ", "u"},{"ｙ", "y"},{"０", "0"},{"４", "4"},{"８", "8"},{"Ｄ", "D"},{"Ｈ", "H"},{"Ｌ", "L"},{"Ｐ", "P"},{"Ｔ", "T"},{"Ｘ", "X"},{"ｄ", "d"},{"ｈ", "h"},{"ｌ", "l"},{"ｐ", "p"},{"ｔ", "t"},{"ｘ", "x"},{"３", "3"},{"７", "7"},{"Ｃ", "C"},{"Ｇ", "G"},{"Ｋ", "K"},{"Ｏ", "O"},{"Ｓ", "S"},{"Ｗ", "W"},{"ｃ", "c"},{"ｇ", "g"},{"ｋ", "k"},{"ｏ", "o"},{"ｓ", "s"},{"ｗ", "w"}};

  std::string new_string = "";
  for (const char& c : s) {
    auto search = accent_map.find(std::to_string(c));
    if (search != accent_map.end()) {
      new_string += search->second;
    } else {
      new_string += std::to_string(c);
    }
  }

  return new_string;
}

std::string normalize(const std::string& s) {
  std::u32string s32;
  unicode::utf8::decode(s.data(), s.size(), s32);
  std::u32string n32 = unicode::to_nfkd(s32.data(), s32.size());
  std::string normal;
  unicode::utf8::encode(n32.data(), n32.size(), normal);

  std::transform(normal.begin(), normal.end(), normal.begin(), [](unsigned char c){ return std::tolower(c); });
  
  normal = accent_fold(normal);
  
  return normal;
}

void cleanup() {
  log("Exiting...");
  try {
    // Wait for any ongoing tasks to finish
    multistate_future_pool.wait();
  } catch (...) {
    log("Force exiting.", WARN);
  }
}