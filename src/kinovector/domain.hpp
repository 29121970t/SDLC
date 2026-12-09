#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace kino {

using Id = std::int64_t;
using Clock = std::int64_t;

enum class Role { Guest, Viewer, Moderator, Admin };
enum class ReviewStatus { Draft, Pending, Published, Rejected, Archived };
enum class SortOrder { Title, Year, Rating };

std::string toString(Role role);
std::optional<Role> roleFromString(const std::string& value);
std::string toString(ReviewStatus status);
std::optional<ReviewStatus> reviewStatusFromString(const std::string& value);

struct User {
    Id id{};
    std::string email;
    std::string displayName;
    Role role{Role::Viewer};
};

struct Film {
    Id id{};
    std::string title;
    int year{};
    std::vector<std::string> genres;
    std::vector<std::string> actors;
    std::vector<std::string> directors;
    std::string description;
    double averageRating{};
    int ratingCount{};
};

struct Rating {
    Id userId{};
    Id filmId{};
    int value{};
    Clock ratedAt{};
};

struct Review {
    Id id{};
    Id userId{};
    Id filmId{};
    std::string body;
    bool spoiler{};
    ReviewStatus status{ReviewStatus::Draft};
    int reportCount{};
    Clock createdAt{};
};

struct Collection {
    Id id{};
    Id ownerId{};
    std::string title;
    bool isPublic{};
    std::vector<Id> filmIds;
};

struct WatchEvent {
    Id userId{};
    Id filmId{};
    Clock watchedAt{};
};

struct Recommendation {
    Id filmId{};
    double score{};
    std::string explanation;
};

struct SearchQuery {
    std::string text;
    std::vector<std::string> genres;
    int yearFrom{};
    int yearTo{};
    double minRating{};
    SortOrder sort{SortOrder::Rating};
    int page{1};
    int pageSize{10};
};

struct SearchResult {
    std::vector<Film> items;
    int total{};
    int page{1};
    int pageSize{10};
};

struct Digest {
    std::vector<Recommendation> items;
    std::string subject;
};

Clock nowEpoch();

std::string toLower(std::string value);
bool containsIgnoreCase(const std::string& haystack, const std::string& needle);
std::vector<std::string> split(const std::string& value, char separator);
std::string join(const std::vector<std::string>& values, char separator);
bool hasGenre(const Film& film, const std::string& genre);

}  // namespace kino
