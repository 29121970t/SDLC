#pragma once

#include "kinovector/domain.hpp"

namespace kino {

/// Порт доступа к данным. Реализации: InMemoryRepository и PostgresRepository.
class KinoRepository {
public:
    virtual ~KinoRepository() = default;

    virtual Id createUser(const User& user) = 0;
    virtual std::optional<User> findUser(Id id) const = 0;
    virtual std::optional<User> findUserByEmail(const std::string& email) const = 0;

    virtual Id createFilm(const Film& film) = 0;
    virtual void updateFilm(const Film& film) = 0;
    virtual std::optional<Film> findFilm(Id id) const = 0;
    virtual std::vector<Film> listFilms() const = 0;

    virtual void upsertRating(const Rating& rating) = 0;
    virtual std::optional<Rating> findRating(Id userId, Id filmId) const = 0;
    virtual std::vector<Rating> listRatingsByUser(Id userId) const = 0;
    virtual std::vector<Rating> listRatingsByFilm(Id filmId) const = 0;

    virtual Id createReview(const Review& review) = 0;
    virtual void updateReview(const Review& review) = 0;
    virtual std::optional<Review> findReview(Id id) const = 0;
    virtual std::vector<Review> listReviewsByFilm(Id filmId) const = 0;
    virtual std::vector<Review> listReviewsByStatus(ReviewStatus status) const = 0;

    virtual Id createCollection(const Collection& collection) = 0;
    virtual void updateCollection(const Collection& collection) = 0;
    virtual std::optional<Collection> findCollection(Id id) const = 0;
    virtual std::vector<Collection> listCollectionsByOwner(Id ownerId) const = 0;
    virtual std::vector<Collection> listPublicCollections() const = 0;

    virtual void appendHistory(const WatchEvent& event) = 0;
    virtual std::vector<WatchEvent> listHistory(Id userId) const = 0;
    virtual void clearHistory(Id userId) = 0;

    virtual void savePreferences(Id userId, const std::vector<std::string>& genres) = 0;
    virtual std::vector<std::string> loadPreferences(Id userId) const = 0;

    virtual void saveFeedback(Id userId, Id filmId, bool liked) = 0;
    virtual std::optional<bool> loadFeedback(Id userId, Id filmId) const = 0;
};

}  // namespace kino
