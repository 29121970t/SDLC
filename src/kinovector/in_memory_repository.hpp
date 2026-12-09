#pragma once

#include "kinovector/repository.hpp"

namespace kino {

/// Реализация порта для модульных тестов и демонстрации без внешней БД.
class InMemoryRepository : public KinoRepository {
public:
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

    std::size_t userCount() const { return users_.size(); }
    std::size_t filmCount() const { return films_.size(); }

private:
    std::map<Id, User> users_;
    std::map<Id, Film> films_;
    std::map<std::pair<Id, Id>, Rating> ratings_;
    std::map<Id, Review> reviews_;
    std::map<Id, Collection> collections_;
    std::vector<WatchEvent> history_;
    std::map<Id, std::vector<std::string>> preferences_;
    std::map<std::pair<Id, Id>, bool> feedback_;

    Id nextUserId_{1};
    Id nextFilmId_{1};
    Id nextReviewId_{1};
    Id nextCollectionId_{1};
};

}  // namespace kino
