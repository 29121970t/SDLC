#include "kinovector/domain.hpp"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <stdexcept>

namespace kino {

std::string toString(Role role) {
    switch (role) {
        case Role::Guest: return "guest";
        case Role::Viewer: return "viewer";
        case Role::Moderator: return "moderator";
        case Role::Admin: return "admin";
    }
    return "viewer";
}

std::optional<Role> roleFromString(const std::string& value) {
    if (value == "guest") return Role::Guest;
    if (value == "viewer") return Role::Viewer;
    if (value == "moderator") return Role::Moderator;
    if (value == "admin") return Role::Admin;
    return std::nullopt;
}

std::string toString(ReviewStatus status) {
    switch (status) {
        case ReviewStatus::Draft: return "draft";
        case ReviewStatus::Pending: return "pending";
        case ReviewStatus::Published: return "published";
        case ReviewStatus::Rejected: return "rejected";
        case ReviewStatus::Archived: return "archived";
    }
    return "draft";
}

std::optional<ReviewStatus> reviewStatusFromString(const std::string& value) {
    if (value == "draft") return ReviewStatus::Draft;
    if (value == "pending") return ReviewStatus::Pending;
    if (value == "published") return ReviewStatus::Published;
    if (value == "rejected") return ReviewStatus::Rejected;
    if (value == "archived") return ReviewStatus::Archived;
    return std::nullopt;
}

Clock nowEpoch() {
    return static_cast<Clock>(std::time(nullptr));
}

std::string toLower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool containsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return toLower(haystack).find(toLower(needle)) != std::string::npos;
}

std::vector<std::string> split(const std::string& value, char separator) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : value) {
        if (c == separator) {
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    parts.push_back(current);
    return parts;
}

std::string join(const std::vector<std::string>& values, char separator) {
    std::string result;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) result.push_back(separator);
        result += values[i];
    }
    return result;
}

bool hasGenre(const Film& film, const std::string& genre) {
    const auto needle = toLower(genre);
    return std::any_of(film.genres.begin(), film.genres.end(), [&](const std::string& item) {
        return toLower(item) == needle;
    });
}

}  // namespace kino
