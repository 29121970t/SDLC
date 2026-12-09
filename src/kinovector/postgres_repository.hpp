#pragma once

#include "kinovector/repository.hpp"

#include <string>

struct pg_conn;

namespace kino {

/// Реализация порта доступа к данным на PostgreSQL через libpq.
class PostgresRepository : public KinoRepository {
public:
    explicit PostgresRepository(const std::string& conninfo);
    ~PostgresRepository() override;

    PostgresRepository(const PostgresRepository&) = delete;
    PostgresRepository& operator=(const PostgresRepository&) = delete;

    void applySchema(const std::string& schemaSql);
    void resetData();

    Id createUser(const User& user) override;
    std::optional<User> findUser(Id id) const override;
    std::optional<User> findUserByEmail(const std::string& email) const override;

    Id createFilm(const Film& film) override;
    void updateFilm(const Film& film) override;
    std::optional<Film> findFilm(Id id) const override;
    std::vector<Film> listFilms() const override;

    void upsertRating(const Rating& rating) override;
    std::optional<Rating> findRating(Id userId, Id filmId) const override;
    std::vector<Rating> listRatingsByUser(Id userId) const override;
    std::vector<Rating> listRatingsByFilm(Id filmId) const override;

    Id createReview(const Review& review) override;
    void updateReview(const Review& review) override;
    std::optional<Review> findReview(Id id) const override;
    std::vector<Review> listReviewsByFilm(Id filmId) const override;
    std::vector<Review> listReviewsByStatus(ReviewStatus status) const override;

    Id createCollection(const Collection& collection) override;
    void updateCollection(const Collection& collection) override;
    std::optional<Collection> findCollection(Id id) const override;
    std::vector<Collection> listCollectionsByOwner(Id ownerId) const override;
    std::vector<Collection> listPublicCollections() const override;

    void appendHistory(const WatchEvent& event) override;
    std::vector<WatchEvent> listHistory(Id userId) const override;
    void clearHistory(Id userId) override;

    void savePreferences(Id userId, const std::vector<std::string>& genres) override;
    std::vector<std::string> loadPreferences(Id userId) const override;

    void saveFeedback(Id userId, Id filmId, bool liked) override;
    std::optional<bool> loadFeedback(Id userId, Id filmId) const override;

private:
    pg_conn* connection_{};
};

}  // namespace kino
