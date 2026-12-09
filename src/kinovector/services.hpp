#pragma once

#include "kinovector/domain.hpp"
#include "kinovector/repository.hpp"

#include <string>
#include <vector>

namespace kino {

struct RecommendationWeights {
    double genre{0.30};
    double rating{0.25};
    double history{0.25};
    double preference{0.20};
};

class AuthService {
public:
    explicit AuthService(KinoRepository& repository) : repository_(repository) {}

    Id registerUser(const std::string& email, const std::string& displayName,
                    Role role = Role::Viewer);
    std::optional<User> login(const std::string& email) const;

private:
    KinoRepository& repository_;
};

class CatalogService {
public:
    explicit CatalogService(KinoRepository& repository) : repository_(repository) {}

    Id addFilm(const Film& film);
    void updateFilm(const Film& film);
    std::optional<Film> detail(Id filmId) const;
    SearchResult search(const SearchQuery& query) const;

private:
    KinoRepository& repository_;
};

class RatingService {
public:
    explicit RatingService(KinoRepository& repository) : repository_(repository) {}

    Rating rate(Id userId, Id filmId, int value, Clock ratedAt = nowEpoch());
    std::optional<Rating> userRating(Id userId, Id filmId) const;

private:
    KinoRepository& repository_;
};

class ReviewService {
public:
    explicit ReviewService(KinoRepository& repository) : repository_(repository) {}

    Id create(Id userId, Id filmId, const std::string& body, bool spoiler,
              Clock createdAt = nowEpoch());
    void submit(Id reviewId);
    void moderate(Id moderatorId, Id reviewId, bool approve);
    void report(Id reporterId, Id reviewId);
    void archive(Id moderatorId, Id reviewId);
    std::optional<Review> get(Id reviewId) const;
    std::vector<Review> publishedForFilm(Id filmId) const;
    std::vector<Review> moderationQueue() const;

private:
    KinoRepository& repository_;
    void requireModerator(Id userId) const;
};

class CollectionService {
public:
    explicit CollectionService(KinoRepository& repository) : repository_(repository) {}

    Id create(Id ownerId, const std::string& title, bool isPublic);
    void addFilm(Id ownerId, Id collectionId, Id filmId);
    void removeFilm(Id ownerId, Id collectionId, Id filmId);
    void setPublic(Id ownerId, Id collectionId, bool isPublic);
    std::optional<Collection> get(Id collectionId) const;
    std::vector<Collection> mine(Id ownerId) const;
    std::vector<Collection> publicCollections() const;

private:
    KinoRepository& repository_;
    Collection requireOwned(Id ownerId, Id collectionId) const;
};

class HistoryService {
public:
    explicit HistoryService(KinoRepository& repository) : repository_(repository) {}

    void record(Id userId, Id filmId, Clock watchedAt = nowEpoch());
    std::vector<WatchEvent> list(Id userId) const;
    void clear(Id userId);

private:
    KinoRepository& repository_;
};

class RecommendationService {
public:
    explicit RecommendationService(KinoRepository& repository,
                                   RecommendationWeights weights = {})
        : repository_(repository), weights_(weights) {}

    std::vector<Recommendation> recommend(Id userId, int limit = 10) const;
    void feedback(Id userId, Id filmId, bool liked);

private:
    KinoRepository& repository_;
    RecommendationWeights weights_;
};

class DigestService {
public:
    DigestService(KinoRepository& repository, RecommendationService& recommendations)
        : repository_(repository), recommendations_(recommendations) {}

    Digest weekly(Id userId) const;

private:
    KinoRepository& repository_;
    RecommendationService& recommendations_;
};

class TmdbClient {
public:
    virtual ~TmdbClient() = default;
    virtual std::optional<Film> fetchById(const std::string& tmdbId) const = 0;
};

class StubTmdbClient : public TmdbClient {
public:
    void add(const std::string& tmdbId, Film film);
    std::optional<Film> fetchById(const std::string& tmdbId) const override;

private:
    std::vector<std::pair<std::string, Film>> films_;
};

class AdminService {
public:
    AdminService(KinoRepository& repository, const TmdbClient& tmdb)
        : repository_(repository), tmdb_(tmdb) {}

    Id createFilm(Id adminId, const Film& film);
    void updateFilm(Id adminId, const Film& film);
    Id importFromTmdb(Id adminId, const std::string& tmdbId);

private:
    KinoRepository& repository_;
    const TmdbClient& tmdb_;
    void requireAdmin(Id userId) const;
};

}  // namespace kino
