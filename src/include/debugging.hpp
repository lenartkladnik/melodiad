#pragma once

#include <meta>
#include <format>
#include <ranges>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

template <class T>
void debug_dump_obj(const T& v, std::string& out, int depth = 0) {
    auto pad = [&](int d) { out.append(static_cast<std::size_t>(d) * 2, ' '); };

    if constexpr (std::is_convertible_v<const T&, std::string_view>) {
        out += std::format("{:?}", std::string_view(v));

    } else if constexpr (std::is_arithmetic_v<T>) {
        out += std::format("{}", v);

    } else if constexpr (std::is_enum_v<T>) {
        static constexpr auto enumerators =
            std::define_static_array(std::meta::enumerators_of(^^T));
        bool found = false;
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            ((v == [:enumerators[I]:]
                  ? (out += std::meta::identifier_of(enumerators[I]), found = true)
                  : false), ...);
        }(std::make_index_sequence<enumerators.size()>{});
        if (!found) out += std::format("{}", std::to_underlying(v));

    } else if constexpr (std::ranges::range<T>) {
        if (std::ranges::empty(v)) {
            out += "[]";
        } else {
            out += "[\n";
            for (const auto& e : v) {
                pad(depth + 1);
                debug_dump_obj(e, out, depth + 1);
                out += ",\n";
            }
            pad(depth);
            out += "]";
        }

    } else if constexpr (std::is_class_v<T>) {
        static constexpr auto members = std::define_static_array(
            std::meta::nonstatic_data_members_of(
                ^^T, std::meta::access_context::current()));

        out += std::meta::identifier_of(^^T);
        out += " {\n";
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            ((pad(depth + 1),
              out += std::meta::identifier_of(members[I]),
              out += ": ",
              debug_dump_obj(v.[:members[I]:], out, depth + 1),
              out += ",\n"), ...);
        }(std::make_index_sequence<members.size()>{});
        pad(depth);
        out += "}";

    } else {
        out += "<unprintable>";
    }
}

template <class T>
std::string debug_dump_obj(const T& v) {
    std::string out;
    debug_dump_obj(v, out);
    return out;
}