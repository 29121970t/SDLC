#include "kinovector/services.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace kino {
namespace {

std::size_t utf8Length(const std::string& value) {
    std::size_t length = 0;
    for (unsigned char c : value) {
        if ((c & 0xC0) != 0x80) ++length;
    }
    return length;
}

void requireUser(const KinoRepository& repository, Id userId) {
    if (!repository.findUser(userId)) {
        throw std::runtime_error("user not found: " + std::to_string(userId));
    }
}

void requireFilm(const KinoRepository& repository, Id filmId) {
    if (!repository.findFilm(filmId)) {
        throw std::runtime_error("film not found: " + std::to_string(filmId));
    }
}

std::string formatRating(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(1) << value;
    return stream.str();
}

}  // namespace

Id AuthService::registerUser(const std::string& email, const std::string& displayName,
                             Role role) {
    if (email.empty() || email.find('@') == std::string::npos) {
        throw std::invalid_argument("valid email is required");
    }
    if (displayName.empty()) {
        throw std::invalid_argument("display name is required");
    }
    if (repository_.findUserByEmail(email)) {
        throw std::runtime_error("email already registered");
    }
    User user;
    user.email = email;
    user.displayName = displayName;
    user.role = role;
    return repository_.createUser(user);
}

std::optional<User> AuthService::login(const std::string& email) const {
    return repository_.findUserByEmail(email);
}

Id CatalogService::addFilm(const Film& film) {
    if (film.title.empty()) throw std::invalid_argument("film title is required");
    if (film.year < 1888 || film.year > 2100) throw std::invalid_argument("invalid release year");
    return repository_.createFilm(film);
}

void CatalogService::updateFilm(const Film& film) {
    if (!repository_.findFilm(film.id)) {
        throw std::runtime_error("film not found: " + std::to_string(film.id));
    }
    repository_.updateFilm(film);
}

std::optional<Film> CatalogService::detail(Id filmId) const {
    return repository_.findFilm(filmId);
}

SearchResult CatalogService::search(const SearchQuery& query) const {
    if (query.page < 1) throw std::invalid_argument("page must be >= 1");
    if (query.pageSize < 1 || query.pageSize > 100) {
        throw std::invalid_argument("pageSize must be between 1 and 100");
    }
    if (query.yearFrom > 0 && query.yearTo > 0 && query.yearFrom > query.yearTo) {
        throw std::invalid_argument("invalid year range");
    }

    std::vector<Film> matched;
    for (const Film& film : repository_.listFilms()) {
        if (!query.text.empty()) {
            bool hit = containsIgnoreCase(film.title, query.text);
            if (!hit) {
                for (const auto& actor : film.actors) {
                    if (containsIgnoreCase(actor, query.text)) {
                        hit = true;
                        break;
                    }
                }
            }
            if (!hit) {
                for (const auto& director : film.directors) {
                    if (containsIgnoreCase(director, query.text)) {
                        hit = true;
                        break;
                    }
                }
            }
            if (!hit) continue;
        }

        bool genresMatch = true;
        for (const auto& genre : query.genres) {
            if (!hasGenre(film, genre)) {
                genresMatch = false;
                break;
            }
        }
        if (!genresMatch) continue;
        if (query.yearFrom > 0 && film.year < query.yearFrom) continue;
        if (query.yearTo > 0 && film.year > query.yearTo) continue;
        if (query.minRating > 0 && film.averageRating < query.minRating) continue;
        matched.push_back(film);
    }

    std::sort(matched.begin(), matched.end(), [&](const Film& left, const Film& right) {
        switch (query.sort) {
            case SortOrder::Title:
                return toLower(left.title) < toLower(right.title);
            case SortOrder::Year:
                if (left.year != right.year) return left.year > right.year;
                return toLower(left.title) < toLower(right.title);
            case SortOrder::Rating:
                if (std::abs(left.averageRating - right.averageRating) > 1e-9) {
                    return left.averageRating > right.averageRating;
                }
                if (left.ratingCount != right.ratingCount) {
                    return left.ratingCount > right.ratingCount;
                }
                return toLower(left.title) < toLower(right.title);
        }
        return left.id < right.id;
    });

    SearchResult result;
    result.total = static_cast<int>(matched.size());
    result.page = query.page;
    result.pageSize = query.pageSize;
    const std::size_t offset = static_cast<std::size_t>(query.page - 1) * query.pageSize;
    for (std::size_t i = offset; i < matched.size() && result.items.size() < static_cast<std::size_t>(query.pageSize); ++i) {
        result.items.push_back(matched[i]);
    }
    return result;
}

Rating RatingService::rate(Id userId, Id filmId, int value, Clock ratedAt) {
    if (value < 1 || value > 10) {
        throw std::invalid_argument("rating must be between 1 and 10");
    }
    requireUser(repository_, userId);
    requireFilm(repository_, filmId);

    Rating rating{userId, filmId, value, ratedAt};
    repository_.upsertRating(rating);

    const auto ratings = repository_.listRatingsByFilm(filmId);
    int sum = 0;
    for (const auto& item : ratings) sum += item.value;
    auto film = repository_.findFilm(filmId);
    film->ratingCount = static_cast<int>(ratings.size());
    film->averageRating = ratings.empty() ? 0.0
                                          : static_cast<double>(sum) / static_cast<double>(ratings.size());
    repository_.updateFilm(*film);
    return rating;
}

std::optional<Rating> RatingService::userRating(Id userId, Id filmId) const {
    return repository_.findRating(userId, filmId);
}

Id ReviewService::create(Id userId, Id filmId, const std::string& body, bool spoiler,
                         Clock createdAt) {
    const auto symbols = utf8Length(body);
    if (symbols < 20 || symbols > 2000) {
        throw std::invalid_argument("review length must be between 20 and 2000 characters");
    }
    requireUser(repository_, userId);
    requireFilm(repository_, filmId);

    Review review;
    review.userId = userId;
    review.filmId = filmId;
    review.body = body;
    review.spoiler = spoiler;
    review.status = ReviewStatus::Draft;
    review.createdAt = createdAt;
    return repository_.createReview(review);
}

void ReviewService::submit(Id reviewId) {
    auto review = repository_.findReview(reviewId);
    if (!review) throw std::runtime_error("review not found");
    if (review->status != ReviewStatus::Draft && review->status != ReviewStatus::Rejected) {
        throw std::logic_error("only draft or rejected review can be submitted");
    }
    review->status = ReviewStatus::Pending;
    repository_.updateReview(*review);
}

void ReviewService::requireModerator(Id userId) const {
    const auto user = repository_.findUser(userId);
    if (!user) throw std::runtime_error("user not found");
    if (user->role != Role::Moderator && user->role != Role::Admin) {
        throw std::runtime_error("moderator role is required");
    }
}

void ReviewService::moderate(Id moderatorId, Id reviewId, bool approve) {
    requireModerator(moderatorId);
    auto review = repository_.findReview(reviewId);
    if (!review) throw std::runtime_error("review not found");
    if (review->status != ReviewStatus::Pending) {
        throw std::logic_error("only pending review can be moderated");
    }
    review->status = approve ? ReviewStatus::Published : ReviewStatus::Rejected;
    repository_.updateReview(*review);
}

void ReviewService::report(Id reporterId, Id reviewId) {
    requireUser(repository_, reporterId);
    auto review = repository_.findReview(reviewId);
    if (!review) throw std::runtime_error("review not found");
    if (review->userId == reporterId) {
        throw std::runtime_error("author cannot report own review");
    }
    if (review->status != ReviewStatus::Published) {
        throw std::logic_error("only published review can be reported");
    }
    ++review->reportCount;
    if (review->reportCount >= 3) {
        review->status = ReviewStatus::Pending;
    }
    repository_.updateReview(*review);
}

void ReviewService::archive(Id moderatorId, Id reviewId) {
    requireModerator(moderatorId);
    auto review = repository_.findReview(reviewId);
    if (!review) throw std::runtime_error("review not found");
    if (review->status != ReviewStatus::Published) {
        throw std::logic_error("only published review can be archived");
    }
    review->status = ReviewStatus::Archived;
    repository_.updateReview(*review);
}

std::optional<Review> ReviewService::get(Id reviewId) const {
    return repository_.findReview(reviewId);
}

std::vector<Review> ReviewService::publishedForFilm(Id filmId) const {
    std::vector<Review> published;
    for (const auto& review : repository_.listReviewsByFilm(filmId)) {
        if (review.status == ReviewStatus::Published) published.push_back(review);
    }
    return published;
}

std::vector<Review> ReviewService::moderationQueue() const {
    return repository_.listReviewsByStatus(ReviewStatus::Pending);
}

Id CollectionService::create(Id ownerId, const std::string& title, bool isPublic) {
    requireUser(repository_, ownerId);
    if (title.empty()) throw std::invalid_argument("collection title is required");
    Collection collection;
    collection.ownerId = ownerId;
    collection.title = title;
    collection.isPublic = isPublic;
    return repository_.createCollection(collection);
}

Collection CollectionService::requireOwned(Id ownerId, Id collectionId) const {
    auto collection = repository_.findCollection(collectionId);
    if (!collection) throw std::runtime_error("collection not found");
    if (collection->ownerId != ownerId) throw std::runtime_error("collection belongs to another user");
    return *collection;
}

void CollectionService::addFilm(Id ownerId, Id collectionId, Id filmId) {
    auto collection = requireOwned(ownerId, collectionId);
    requireFilm(repository_, filmId);
    if (std::find(collection.filmIds.begin(), collection.filmIds.end(), filmId) == collection.filmIds.end()) {
        collection.filmIds.push_back(filmId);
        repository_.updateCollection(collection);
    }
}

void CollectionService::removeFilm(Id ownerId, Id collectionId, Id filmId) {
    auto collection = requireOwned(ownerId, collectionId);
    collection.filmIds.erase(std::remove(collection.filmIds.begin(), collection.filmIds.end(), filmId),
                             collection.filmIds.end());
    repository_.updateCollection(collection);
}

void CollectionService::setPublic(Id ownerId, Id collectionId, bool isPublic) {
    auto collection = requireOwned(ownerId, collectionId);
    collection.isPublic = isPublic;
    repository_.updateCollection(collection);
}

std::optional<Collection> CollectionService::get(Id collectionId) const {
    return repository_.findCollection(collectionId);
}

std::vector<Collection> CollectionService::mine(Id ownerId) const {
    return repository_.listCollectionsByOwner(ownerId);
}

std::vector<Collection> CollectionService::publicCollections() const {
    return repository_.listPublicCollections();
}

void HistoryService::record(Id userId, Id filmId, Clock watchedAt) {
    requireUser(repository_, userId);
    requireFilm(repository_, filmId);
    repository_.appendHistory(WatchEvent{userId, filmId, watchedAt});
}

std::vector<WatchEvent> HistoryService::list(Id userId) const {
    return repository_.listHistory(userId);
}

void HistoryService::clear(Id userId) {
    repository_.clearHistory(userId);
}

std::vector<Recommendation> RecommendationService::recommend(Id userId, int limit) const {
    if (limit <= 0) return {};
    requireUser(repository_, userId);

    const auto films = repository_.listFilms();
    std::map<Id, Film> filmById;
    for (const auto& film : films) filmById[film.id] = film;

    const auto preferences = repository_.loadPreferences(userId);
    const auto ratings = repository_.listRatingsByUser(userId);
    const auto history = repository_.listHistory(userId);

    std::map<std::string, double> genreWeights;
    std::map<std::string, double> preferenceWeights;
    std::map<std::string, double> historyWeights;
    std::set<Id> ratedFilms;

    for (const auto& genre : preferences) {
        preferenceWeights[toLower(genre)] += 1.0;
    }
    for (const auto& rating : ratings) {
        ratedFilms.insert(rating.filmId);
        if (rating.value < 7) continue;
        const auto it = filmById.find(rating.filmId);
        if (it == filmById.end()) continue;
        for (const auto& genre : it->second.genres) {
            genreWeights[toLower(genre)] += static_cast<double>(rating.value) / 10.0;
        }
    }
    for (const auto& event : history) {
        const auto it = filmById.find(event.filmId);
        if (it == filmById.end()) continue;
        for (const auto& genre : it->second.genres) {
            historyWeights[toLower(genre)] += 0.5;
        }
    }

    auto total = [](const std::map<std::string, double>& weights) {
        double sum = 0.0;
        for (const auto& [key, value] : weights) {
            (void)key;
            sum += value;
        }
        return sum;
    };
    const double genreTotal = total(genreWeights);
    const double preferenceTotal = total(preferenceWeights);
    const double historyTotal = total(historyWeights);
    const bool hasSignals = genreTotal > 0 || preferenceTotal > 0 || historyTotal > 0;

    std::vector<Recommendation> recommendations;
    for (const auto& film : films) {
        if (ratedFilms.count(film.id) != 0) continue;
        if (repository_.loadFeedback(userId, film.id) == false) continue;

        double genreScore = 0.0;
        double preferenceScore = 0.0;
        double historyScore = 0.0;
        std::string bestGenre;
        double bestGenreWeight = -1.0;
        for (const auto& genre : film.genres) {
            const auto key = toLower(genre);
            const auto genreIt = genreWeights.find(key);
            const auto preferenceIt = preferenceWeights.find(key);
            const auto historyIt = historyWeights.find(key);
            if (genreIt != genreWeights.end()) genreScore += genreIt->second;
            if (preferenceIt != preferenceWeights.end()) preferenceScore += preferenceIt->second;
            if (historyIt != historyWeights.end()) historyScore += historyIt->second;
            const double weight = (genreIt != genreWeights.end() ? genreIt->second : 0.0) +
                                  (preferenceIt != preferenceWeights.end() ? preferenceIt->second : 0.0) +
                                  (historyIt != historyWeights.end() ? historyIt->second : 0.0);
            if (weight > bestGenreWeight) {
                bestGenreWeight = weight;
                bestGenre = genre;
            }
        }
        if (genreTotal > 0) genreScore /= genreTotal;
        if (preferenceTotal > 0) preferenceScore /= preferenceTotal;
        if (historyTotal > 0) historyScore /= historyTotal;

        const double ratingScore = film.averageRating / 10.0;
        double score = weights_.genre * genreScore + weights_.rating * ratingScore +
                       weights_.history * historyScore + weights_.preference * preferenceScore;
        if (repository_.loadFeedback(userId, film.id) == true) score += 0.05;

        std::string explanation;
        if (!hasSignals) {
            explanation = "Популярный фильм с рейтингом " + formatRating(film.averageRating);
        } else if (genreScore >= preferenceScore && genreScore >= historyScore &&
                   genreScore >= ratingScore && genreScore > 0) {
            explanation = "Совпадение по жанру: " + bestGenre;
        } else if (preferenceScore >= historyScore && preferenceScore >= ratingScore &&
                   preferenceScore > 0) {
            explanation = "Соответствует вашим предпочтениям: " + bestGenre;
        } else if (historyScore >= ratingScore && historyScore > 0) {
            explanation = "Похоже на фильмы из вашей истории";
        } else {
            explanation = "Высокий средний рейтинг: " + formatRating(film.averageRating);
        }

        recommendations.push_back(Recommendation{film.id, score, explanation});
    }

    std::sort(recommendations.begin(), recommendations.end(),
              [&](const Recommendation& left, const Recommendation& right) {
                  if (std::abs(left.score - right.score) > 1e-9) return left.score > right.score;
                  const auto& leftFilm = filmById.at(left.filmId);
                  const auto& rightFilm = filmById.at(right.filmId);
                  if (std::abs(leftFilm.averageRating - rightFilm.averageRating) > 1e-9) {
                      return leftFilm.averageRating > rightFilm.averageRating;
                  }
                  return left.filmId < right.filmId;
              });

    if (recommendations.empty() && !films.empty()) {
        std::vector<Film> fallback = films;
        std::sort(fallback.begin(), fallback.end(), [](const Film& left, const Film& right) {
            if (std::abs(left.averageRating - right.averageRating) > 1e-9) {
                return left.averageRating > right.averageRating;
            }
            return left.id < right.id;
        });
        for (const auto& film : fallback) {
            if (ratedFilms.count(film.id) != 0) continue;
            if (repository_.loadFeedback(userId, film.id) == false) continue;
            recommendations.push_back(Recommendation{film.id, film.averageRating / 10.0,
                                                     "Популярный фильм с рейтингом " +
                                                         formatRating(film.averageRating)});
            if (static_cast<int>(recommendations.size()) >= limit) break;
        }
    }

    if (static_cast<int>(recommendations.size()) > limit) {
        recommendations.resize(static_cast<std::size_t>(limit));
    }
    return recommendations;
}

void RecommendationService::feedback(Id userId, Id filmId, bool liked) {
    requireUser(repository_, userId);
    requireFilm(repository_, filmId);
    repository_.saveFeedback(userId, filmId, liked);
}

Digest DigestService::weekly(Id userId) const {
    requireUser(repository_, userId);
    Digest digest;
    digest.subject = "КиноВектор: подборка недели";
    digest.items = recommendations_.recommend(userId, 5);
    return digest;
}

void StubTmdbClient::add(const std::string& tmdbId, Film film) {
    films_.emplace_back(tmdbId, std::move(film));
}

std::optional<Film> StubTmdbClient::fetchById(const std::string& tmdbId) const {
    for (const auto& [id, film] : films_) {
        if (id == tmdbId) return film;
    }
    return std::nullopt;
}

void AdminService::requireAdmin(Id userId) const {
    const auto user = repository_.findUser(userId);
    if (!user) throw std::runtime_error("user not found");
    if (user->role != Role::Admin) throw std::runtime_error("admin role is required");
}

Id AdminService::createFilm(Id adminId, const Film& film) {
    requireAdmin(adminId);
    if (film.title.empty()) throw std::invalid_argument("film title is required");
    if (film.year < 1888 || film.year > 2100) throw std::invalid_argument("invalid release year");
    return repository_.createFilm(film);
}

void AdminService::updateFilm(Id adminId, const Film& film) {
    requireAdmin(adminId);
    if (!repository_.findFilm(film.id)) throw std::runtime_error("film not found");
    repository_.updateFilm(film);
}

Id AdminService::importFromTmdb(Id adminId, const std::string& tmdbId) {
    requireAdmin(adminId);
    const auto imported = tmdb_.fetchById(tmdbId);
    if (!imported) throw std::runtime_error("TMDB film not found: " + tmdbId);

    for (const auto& film : repository_.listFilms()) {
        if (toLower(film.title) == toLower(imported->title) && film.year == imported->year) {
            Film updated = *imported;
            updated.id = film.id;
            updated.averageRating = film.averageRating;
            updated.ratingCount = film.ratingCount;
            repository_.updateFilm(updated);
            return film.id;
        }
    }
    return repository_.createFilm(*imported);
}

}  // namespace kino
