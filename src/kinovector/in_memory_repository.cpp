#include "kinovector/in_memory_repository.hpp"

#include <algorithm>

namespace kino {

Id InMemoryRepository::createUser(const User& user) {
    User stored = user;
    stored.id = nextUserId_++;
    users_[stored.id] = stored;
    return stored.id;
}

std::optional<User> InMemoryRepository::findUser(Id id) const {
    const auto it = users_.find(id);
    if (it == users_.end()) return std::nullopt;
    return it->second;
}

std::optional<User> InMemoryRepository::findUserByEmail(const std::string& email) const {
    for (const auto& [id, user] : users_) {
        (void)id;
        if (toLower(user.email) == toLower(email)) return user;
    }
    return std::nullopt;
}

Id InMemoryRepository::createFilm(const Film& film) {
    Film stored = film;
    stored.id = nextFilmId_++;
    films_[stored.id] = stored;
    return stored.id;
}

void InMemoryRepository::updateFilm(const Film& film) {
    films_[film.id] = film;
}

std::optional<Film> InMemoryRepository::findFilm(Id id) const {
    const auto it = films_.find(id);
    if (it == films_.end()) return std::nullopt;
    return it->second;
}

std::vector<Film> InMemoryRepository::listFilms() const {
    std::vector<Film> result;
    result.reserve(films_.size());
    for (const auto& [id, film] : films_) {
        (void)id;
        result.push_back(film);
    }
    return result;
}

void InMemoryRepository::upsertRating(const Rating& rating) {
    ratings_[{rating.userId, rating.filmId}] = rating;
}

std::optional<Rating> InMemoryRepository::findRating(Id userId, Id filmId) const {
    const auto it = ratings_.find({userId, filmId});
    if (it == ratings_.end()) return std::nullopt;
    return it->second;
}

std::vector<Rating> InMemoryRepository::listRatingsByUser(Id userId) const {
    std::vector<Rating> result;
    for (const auto& [key, rating] : ratings_) {
        if (key.first == userId) result.push_back(rating);
    }
    return result;
}

std::vector<Rating> InMemoryRepository::listRatingsByFilm(Id filmId) const {
    std::vector<Rating> result;
    for (const auto& [key, rating] : ratings_) {
        if (key.second == filmId) result.push_back(rating);
    }
    return result;
}

Id InMemoryRepository::createReview(const Review& review) {
    Review stored = review;
    stored.id = nextReviewId_++;
    reviews_[stored.id] = stored;
    return stored.id;
}

void InMemoryRepository::updateReview(const Review& review) {
    reviews_[review.id] = review;
}

std::optional<Review> InMemoryRepository::findReview(Id id) const {
    const auto it = reviews_.find(id);
    if (it == reviews_.end()) return std::nullopt;
    return it->second;
}

std::vector<Review> InMemoryRepository::listReviewsByFilm(Id filmId) const {
    std::vector<Review> result;
    for (const auto& [id, review] : reviews_) {
        (void)id;
        if (review.filmId == filmId) result.push_back(review);
    }
    return result;
}

std::vector<Review> InMemoryRepository::listReviewsByStatus(ReviewStatus status) const {
    std::vector<Review> result;
    for (const auto& [id, review] : reviews_) {
        (void)id;
        if (review.status == status) result.push_back(review);
    }
    return result;
}

Id InMemoryRepository::createCollection(const Collection& collection) {
    Collection stored = collection;
    stored.id = nextCollectionId_++;
    collections_[stored.id] = stored;
    return stored.id;
}

void InMemoryRepository::updateCollection(const Collection& collection) {
    collections_[collection.id] = collection;
}

std::optional<Collection> InMemoryRepository::findCollection(Id id) const {
    const auto it = collections_.find(id);
    if (it == collections_.end()) return std::nullopt;
    return it->second;
}

std::vector<Collection> InMemoryRepository::listCollectionsByOwner(Id ownerId) const {
    std::vector<Collection> result;
    for (const auto& [id, collection] : collections_) {
        (void)id;
        if (collection.ownerId == ownerId) result.push_back(collection);
    }
    return result;
}

std::vector<Collection> InMemoryRepository::listPublicCollections() const {
    std::vector<Collection> result;
    for (const auto& [id, collection] : collections_) {
        (void)id;
        if (collection.isPublic) result.push_back(collection);
    }
    return result;
}

void InMemoryRepository::appendHistory(const WatchEvent& event) {
    history_.push_back(event);
}

std::vector<WatchEvent> InMemoryRepository::listHistory(Id userId) const {
    std::vector<WatchEvent> result;
    for (const auto& event : history_) {
        if (event.userId == userId) result.push_back(event);
    }
    std::reverse(result.begin(), result.end());
    return result;
}

void InMemoryRepository::clearHistory(Id userId) {
    history_.erase(std::remove_if(history_.begin(), history_.end(),
                                  [&](const WatchEvent& event) { return event.userId == userId; }),
                   history_.end());
}

void InMemoryRepository::savePreferences(Id userId, const std::vector<std::string>& genres) {
    preferences_[userId] = genres;
}

std::vector<std::string> InMemoryRepository::loadPreferences(Id userId) const {
    const auto it = preferences_.find(userId);
    if (it == preferences_.end()) return {};
    return it->second;
}

void InMemoryRepository::saveFeedback(Id userId, Id filmId, bool liked) {
    feedback_[{userId, filmId}] = liked;
}

std::optional<bool> InMemoryRepository::loadFeedback(Id userId, Id filmId) const {
    const auto it = feedback_.find({userId, filmId});
    if (it == feedback_.end()) return std::nullopt;
    return it->second;
}

}  // namespace kino
