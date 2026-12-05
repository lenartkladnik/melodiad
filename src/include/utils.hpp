/*
* utils.hpp
*
* Copyright (C) 2026  Lenart Kladnik
* You may use, distribute and modify this code under the terms of the GPL license,
* see LICENSE file.
*
* For version information, see main.cpp
*/

#pragma once

#include <string>
#include <future>
#include <chrono>
#include <print>
#include <meta>

// Disable warnings produced by external libs
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

#include "../../external/lib/httplib.h"
#include "../../external/lib/nlohmann/json.hpp"

#pragma GCC diagnostic pop // Enable all warnings

#include "../../external/lib/BS_thread_pool.hpp"

template<typename TIterable>
void debug_print_iterable(TIterable& iterable, std::string sep = ", ") {
  std::print("{}", "{");
  for (const auto& i : iterable) {
    std::print("\"{}\"{}", i, sep);
  }
  std::print("\x1b[{}D", sep.size());
  std::println("{}", "}");
}

#ifdef ERROR // httplib.h defines ERROR
#undef ERROR
#endif

enum LogType {
  INFO,
  WARN,
  ERROR,
  REQUEST,
};

void log(const std::string msg, const LogType type = INFO);
void log_request(const httplib::Request& req);
std::string exec(const char* cmd);
bool resize_image(std::string path, std::string output, size_t target_size_x, size_t target_size_y);
bool is_string_valid_name(const std::string& s);
void mkdir(std::string path);
bool must_exist(std::string path);
std::string get_stem(std::string path);
std::string insert_in_stem(std::string path, std::string s);
std::string get_next_available_path(std::string path);
float matching_song(std::string query, std::string song_title, std::string song_artist, size_t threshold);
std::string escape_csv(const std::string& s);
std::string title_string(const std::string& s);
std::string url_encode(const std::string& value);
int DamerauLevenshtein(const std::string& s, const std::string& t);
std::string accent_fold(const std::string& s);
std::string normalize(const std::string& s);
void cleanup();

template<typename T> T convert(const std::string& s);
template<typename T> T from_json(const std::string& json);

template<typename T>
constexpr std::string_view sql_type() {
  if constexpr (std::is_integral_v<T>) return "INTEGER";
  else if constexpr (std::is_floating_point_v<T>) return "REAL";
  else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, const char*>) return "TEXT";
  else if constexpr (std::is_same_v<T, bool>) return "BOOL";
  else return "TEXT"; // json
}

template<typename TAnnotation>
consteval bool has_annotation(const std::meta::info& r) {
  for (const auto& annotation : std::meta::annotations_of(r)) {
    if (std::meta::remove_const(std::meta::type_of(annotation)) == ^^TAnnotation) {
      return true;
    }
  }

  return false;
}

// Source: https://stackoverflow.com/a/10930078/22037168

template <std::size_t... Indices>
struct indices {
    using next = indices<Indices..., sizeof...(Indices)>;
};
template <std::size_t N>
struct build_indices {
    using type = typename build_indices<N-1>::type::next;
};
template <>
struct build_indices<0> {
    using type = indices<>;
};
template <std::size_t N>
using BuildIndices = typename build_indices<N>::type;

// Adapted from: https://stackoverflow.com/a/11044592/22037168

template<typename TObj, size_t num_args>
struct unpack_constructor {
private:
  template<typename TArg, size_t... I>
  TObj call(const std::vector<TArg> &args, indices<I...>) const {
    [[maybe_unused]]
    constexpr auto members = std::define_static_array(std::meta::nonstatic_data_members_of(^^TObj, std::meta::access_context::current()));

    return TObj{convert<std::remove_cvref_t<typename [: std::meta::type_of(members[I]) :]>>(args[I])...};
  }

public:
  template<typename TArg>
  TObj operator () (const std::vector<TArg> &args) const {
    assert(args.size() == num_args); // just to be sure
    return call(args, BuildIndices<num_args>{});
  }
};

// From: https://en.cppreference.com/cpp/meta/reflection (example; at the bottom of the page)
struct Json
{
    template <typename T>
    static constexpr std::string dump(const T& obj)
    {
        std::string out = "{";
        constexpr auto ctx = std::meta::access_context::unchecked();
        constexpr auto size = std::meta::nonstatic_data_members_of(^^T, ctx).size();
        template for (unsigned i{1}; constexpr auto m :
            std::define_static_array(std::meta::nonstatic_data_members_of(^^T, ctx)))
        {
            out += "\"" + std::string(std::meta::identifier_of(m)) + "\": ",
            append_value(out, obj.[:m:]);
            out = out + (i++ == size ? "" : ",");
        }
        return out += '}';
    }

private:
    template <typename T>
    static constexpr void append_value(std::string& out, const T& v)
    {
        if constexpr (constexpr auto D = std::meta::dealias(^^T); D == ^^bool)
            out += v ? "true" : "false";
        else if constexpr (std::meta::is_arithmetic_type(D))
            out += std::to_string(v);
        else if constexpr (std::meta::is_convertible_type(D, ^^std::string_view))
            out = out + '"' + v + '"';
        else if constexpr (std::ranges::range<T>)
        {
            out += '[';
            for (int first{}; const auto& e : v)
                out += std::string(first++ ? ", " : ""),
                append_value(out, e);
            out += ']';
        }
        else
            out += '\n' + dump(v); // recursion if “v” is an aggregate
    }
};

template<typename T>
std::string general_to_string(T o) {
  if constexpr (std::is_same_v<T, std::string>){
    return o;
  } else if constexpr (std::is_same_v<T, const char*>) {
    return std::string(o);
  } else if constexpr (std::is_arithmetic_v<T>) {
    return std::to_string(o);
  } else {
    return Json::dump<T>(o);
  }
  return ""; // don't remove, won't compile without
}

template<typename T>
T from_json(const std::string& json) {
  auto parsed = nlohmann::json::parse(json);

  std::vector<std::string> sorted_members = {};

  template for (constexpr auto member : std::define_static_array(std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()))) {
    for (const auto& [key, value] : parsed.items()) {
      if (key == std::meta::identifier_of(member)) {
        sorted_members.push_back(value.is_string() ? value.get<std::string>() : value.dump());
      }
    }
  }

  constexpr size_t N = std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()).size();

  if (N != sorted_members.size()) {
    return T();
  }

  return unpack_constructor<T, N>{}(sorted_members);
}

template<typename T>
T convert(const std::string& s) {
  if constexpr (std::is_same_v<T, bool>) {
    if (s == "true" || s == "1") return true;
    if (s == "false" || s == "0") return false;
    throw std::invalid_argument("When converting: Invalid bool '" + s + "'.");
  } else if constexpr (std::is_convertible_v<T, std::string>) {
    std::string r = s;
    // remove quotes around string
    r.erase(r.begin());
    r.pop_back();

    return r;
  } else if constexpr (std::is_integral_v<T>) {
    T v{};
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    assert(ec == std::errc{});
    return v;
  } else if constexpr (std::is_floating_point_v<T>) {
    return static_cast<T>(std::stod(s));
  } else {
    std::string json = s;
    std::replace(json.begin(), json.end(), '\'', '\"');
    json.erase(json.begin());
    json.pop_back();

    return from_json<T>(json);
  }
}

template<typename TChar>
std::vector<std::basic_string<TChar>> split_string(const std::basic_string<TChar>& s, TChar delim) {
  std::vector<std::basic_string<TChar>> result;
  if (s.empty()) return result;
  size_t from = 0;
  while (1) {
    size_t pos = s.find(delim, from);
    if (pos == std::string::npos) {
      if (from < s.size()) {
        result.emplace_back(s.substr(from));
      }
      break;
    }
    auto subs = s.substr(from, pos - from);
    if (!subs.empty())
      result.emplace_back(subs);
    from = pos + 1;
  }
  return result;
}

template<typename T>
bool is_future_ready(const std::future<T>& f) {
  return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

inline BS::thread_pool<> multistate_future_pool;

template<typename T>
class MultistateFuture {
  public:
    std::vector<std::future<T>> futures;
    std::vector<size_t> desires;

    template<typename TFunc>
    void launch(TFunc func, size_t desire) {
      futures.emplace_back(multistate_future_pool.submit_task(std::move(func)));
      desires.push_back(desire);
    }

    std::optional<T> get() {
      size_t i = 0;
      int max_desire = -1;

      std::optional<T> result;

      for (auto& future : futures) {
        if (is_future_ready(future)) {
          if ((int)desires[i] > max_desire) {
            max_desire = (int)desires[i];
            result = future.get();
          }
        }

        i++;
      }

      return result;
    }

    void wait_for(size_t min_desire) {
      while (1) {
        bool all_ready = true;

        size_t i = 0;
        for (const auto& future : futures) {
          if (is_future_ready(future)) {
            if (desires[i] >= min_desire)
              break;
          } else {
            all_ready = false;
          }

          i++;
        }

        if (all_ready) // Even if min_desire wasn't hit exit when all the futures complete
          break;

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }

    void wait() {
      while (1) {
        bool all_ready = true;

        for (const auto& future : futures) {
          if (!is_future_ready(future))
            all_ready = false;
        }

        if (all_ready)
          break;

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }

    bool is_done(int desire = -1) {
      // -1 desire means wait for all to finish
      int i = 0;
      for (const auto& future : futures) {
        if (desire < 0 && !is_future_ready(future))
          return false;

        if (is_future_ready(future) && (int)desires[i] >= desire)
          return true;

        i++;
      }

      if (desire < 0)
        return true;

      return false;
    }
};