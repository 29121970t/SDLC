#include "kinovector/postgres_repository.hpp"

#include <libpq-fe.h>

#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace kino {
namespace {

using Row = std::vector<std::optional<std::string>>;
using Result = std::vector<Row>;

[[noreturn]] void throwPg(PGconn* /*connection*/, PGresult* result, const std::string& sql) {
    std::string message = PQresultErrorMessage(result);
    PQclear(result);
    throw std::runtime_error("PostgreSQL error: " + message + " | SQL: " + sql);
}

Result exec(PGconn* connection, const std::string& sql,
            const std::vector<std::optional<std::string>>& params = {}) {
    std::vector<const char*> values;
    values.reserve(params.size());
    for (const auto& param : params) {
        values.push_back(param ? param->c_str() : nullptr);
    }
    PGresult* result = PQexecParams(connection, sql.c_str(), static_cast<int>(params.size()),
                                    nullptr, values.data(), nullptr, nullptr, 0);
    if (!result) {
        throw std::runtime_error("PostgreSQL error: " + std::string(PQerrorMessage(connection)));
    }
    const auto status = PQresultStatus(result);
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK) {
        throwPg(connection, result, sql);
    }

    Result rows;
    const int rowCount = PQntuples(result);
    const int fieldCount = PQnfields(result);
    rows.reserve(static_cast<std::size_t>(rowCount));
    for (int row = 0; row < rowCount; ++row) {
        Row valuesRow;
        valuesRow.reserve(static_cast<std::size_t>(fieldCount));
        for (int field = 0; field < fieldCount; ++field) {
            if (PQgetisnull(result, row, field)) {
                valuesRow.emplace_back(std::nullopt);
            } else {
                valuesRow.emplace_back(std::string(PQgetvalue(result, row, field)));
            }
        }
        rows.push_back(std::move(valuesRow));
    }
    PQclear(result);
    return rows;
}

std::string text(const Row& row, std::size_t index) {
    return row.at(index).value_or("");
}

Id idValue(const Row& row, std::size_t index) {
    return static_cast<Id>(std::stoll(text(row, index)));
}

int intValue(const Row& row, std::size_t index) {
    return std::stoi(text(row, index));
}

double doubleValue(const Row& row, std::size_t index) {
    return std::stod(text(row, index));
}

Clock clockValue(const Row& row, std::size_t index) {
    return static_cast<Clock>(std::stoll(text(row, index)));
}

bool boolValue(const Row& row, std::size_t index) {
    const auto value = text(row, index);
    return value == "t" || value == "true" || value == "1";
}

std::string listValue(const std::vector<std::string>& values) {
    return join(values, '|');
}

std::vector<std::string> parseList(const std::string& value) {
    if (value.empty()) return {};
    return split(value, '|');
}

Film filmFromRow(const Row& row) {
    Film film;
    film.id = idValue(row, 0);
    film.title = text(row, 1);
    film.year = intValue(row, 2);
    film.genres = parseList(text(row, 3));
    film.actors = parseList(text(row, 4));
    film.directors = parseList(text(row, 5));
    film.description = text(row, 6);
    film.averageRating = doubleValue(row, 7);
    film.ratingCount = intValue(row, 8);
    return film;
}

User userFromRow(const Row& row) {
    User user;
    user.id = idValue(row, 0);
    user.email = text(row, 1);
    user.displayName = text(row, 2);
    user.role = roleFromString(text(row, 3)).value_or(Role::Viewer);
    return user;
}

Review reviewFromRow(const Row& row) {
    Review review;
    review.id = idValue(row, 0);
    review.userId = idValue(row, 1);
    review.filmId = idValue(row, 2);
    review.body = text(row, 3);
    review.spoiler = boolValue(row, 4);
    review.status = reviewStatusFromString(text(row, 5)).value_or(ReviewStatus::Draft);
    review.reportCount = intValue(row, 6);
    review.createdAt = clockValue(row, 7);
    return review;
}

const char* kFilmColumns =
    "id, title, release_year, genres, actors, directors, description, average_rating, rating_count";

const char* kReviewColumns =
    "id, user_id, film_id, body, spoiler, status, report_count, created_at";

}  // namespace

PostgresRepository::PostgresRepository(const std::string& conninfo) {
    connection_ = PQconnectdb(conninfo.c_str());
    if (!connection_ || PQstatus(connection_) != CONNECTION_OK) {
        const std::string message = connection_ ? PQerrorMessage(connection_) : "null connection";
        if (connection_) PQfinish(connection_);
        connection_ = nullptr;
        throw std::runtime_error("PostgreSQL connection failed: " + message);
    }
}

PostgresRepository::~PostgresRepository() {
    if (connection_) PQfinish(connection_);
}

void PostgresRepository::applySchema(const std::string& schemaSql) {
    PGresult* result = PQexec(connection_, schemaSql.c_str());
    if (!result) {
        throw std::runtime_error("PostgreSQL error: " + std::string(PQerrorMessage(connection_)));
    }
    const auto status = PQresultStatus(result);
    if (status != PGRES_COMMAND_OK && status != PGRES_TUPLES_OK) {
        throwPg(connection_, result, "applySchema");
    }
    PQclear(result);
}

void PostgresRepository::resetData() {
    exec(connection_,
         "TRUNCATE TABLE recommendation_feedback, preferences, watch_history, collection_films, "
         "collections, reviews, ratings, films, users RESTART IDENTITY CASCADE");
}

Id PostgresRepository::createUser(const User& user) {
    const auto rows = exec(connection_,
                           "INSERT INTO users(email, display_name, role) VALUES ($1,$2,$3) RETURNING id",
                           {user.email, user.displayName, toString(user.role)});
    return idValue(rows.at(0), 0);
}

std::optional<User> PostgresRepository::findUser(Id id) const {
    const auto rows = exec(connection_,
                           "SELECT id, email, display_name, role FROM users WHERE id=$1",
                           {std::to_string(id)});
    if (rows.empty()) return std::nullopt;
    return userFromRow(rows[0]);
}

std::optional<User> PostgresRepository::findUserByEmail(const std::string& email) const {
    const auto rows = exec(connection_,
                           "SELECT id, email, display_name, role FROM users WHERE lower(email)=lower($1)",
                           {email});
    if (rows.empty()) return std::nullopt;
    return userFromRow(rows[0]);
}

Id PostgresRepository::createFilm(const Film& film) {
    const auto rows = exec(
        connection_,
        "INSERT INTO films(title, release_year, genres, actors, directors, description, average_rating, rating_count) "
        "VALUES ($1,$2,$3,$4,$5,$6,$7,$8) RETURNING id",
        {film.title, std::to_string(film.year), listValue(film.genres), listValue(film.actors),
         listValue(film.directors), film.description, std::to_string(film.averageRating),
         std::to_string(film.ratingCount)});
    return idValue(rows.at(0), 0);
}

void PostgresRepository::updateFilm(const Film& film) {
    exec(connection_,
         "UPDATE films SET title=$2, release_year=$3, genres=$4, actors=$5, directors=$6, "
         "description=$7, average_rating=$8, rating_count=$9 WHERE id=$1",
         {std::to_string(film.id), film.title, std::to_string(film.year), listValue(film.genres),
          listValue(film.actors), listValue(film.directors), film.description,
          std::to_string(film.averageRating), std::to_string(film.ratingCount)});
}

std::optional<Film> PostgresRepository::findFilm(Id id) const {
    const auto rows = exec(connection_,
                           std::string("SELECT ") + kFilmColumns + " FROM films WHERE id=$1",
                           {std::to_string(id)});
    if (rows.empty()) return std::nullopt;
    return filmFromRow(rows[0]);
}

std::vector<Film> PostgresRepository::listFilms() const {
    const auto rows = exec(connection_,
                           std::string("SELECT ") + kFilmColumns + " FROM films ORDER BY id");
    std::vector<Film> films;
    films.reserve(rows.size());
    for (const auto& row : rows) films.push_back(filmFromRow(row));
    return films;
}

void PostgresRepository::upsertRating(const Rating& rating) {
    exec(connection_,
         "INSERT INTO ratings(user_id, film_id, value, rated_at) VALUES ($1,$2,$3,$4) "
         "ON CONFLICT (user_id, film_id) DO UPDATE SET value=EXCLUDED.value, rated_at=EXCLUDED.rated_at",
         {std::to_string(rating.userId), std::to_string(rating.filmId),
          std::to_string(rating.value), std::to_string(rating.ratedAt)});
}

std::optional<Rating> PostgresRepository::findRating(Id userId, Id filmId) const {
    const auto rows = exec(connection_,
                           "SELECT value, rated_at FROM ratings WHERE user_id=$1 AND film_id=$2",
                           {std::to_string(userId), std::to_string(filmId)});
    if (rows.empty()) return std::nullopt;
    return Rating{userId, filmId, intValue(rows[0], 0), clockValue(rows[0], 1)};
}

std::vector<Rating> PostgresRepository::listRatingsByUser(Id userId) const {
    const auto rows = exec(connection_,
                           "SELECT film_id, value, rated_at FROM ratings WHERE user_id=$1 ORDER BY film_id",
                           {std::to_string(userId)});
    std::vector<Rating> ratings;
    ratings.reserve(rows.size());
    for (const auto& row : rows) {
        ratings.push_back(Rating{userId, idValue(row, 0), intValue(row, 1), clockValue(row, 2)});
    }
    return ratings;
}

std::vector<Rating> PostgresRepository::listRatingsByFilm(Id filmId) const {
    const auto rows = exec(connection_,
                           "SELECT user_id, value, rated_at FROM ratings WHERE film_id=$1 ORDER BY user_id",
                           {std::to_string(filmId)});
    std::vector<Rating> ratings;
    ratings.reserve(rows.size());
    for (const auto& row : rows) {
        ratings.push_back(Rating{idValue(row, 0), filmId, intValue(row, 1), clockValue(row, 2)});
    }
    return ratings;
}

Id PostgresRepository::createReview(const Review& review) {
    const auto rows = exec(
        connection_,
        "INSERT INTO reviews(user_id, film_id, body, spoiler, status, report_count, created_at) "
        "VALUES ($1,$2,$3,$4,$5,$6,$7) RETURNING id",
        {std::to_string(review.userId), std::to_string(review.filmId), review.body,
         review.spoiler ? "true" : "false", toString(review.status),
         std::to_string(review.reportCount), std::to_string(review.createdAt)});
    return idValue(rows.at(0), 0);
}

void PostgresRepository::updateReview(const Review& review) {
    exec(connection_,
         "UPDATE reviews SET body=$2, spoiler=$3, status=$4, report_count=$5 WHERE id=$1",
         {std::to_string(review.id), review.body, review.spoiler ? "true" : "false",
          toString(review.status), std::to_string(review.reportCount)});
}

std::optional<Review> PostgresRepository::findReview(Id id) const {
    const auto rows = exec(connection_,
                           std::string("SELECT ") + kReviewColumns + " FROM reviews WHERE id=$1",
                           {std::to_string(id)});
    if (rows.empty()) return std::nullopt;
    return reviewFromRow(rows[0]);
}

std::vector<Review> PostgresRepository::listReviewsByFilm(Id filmId) const {
    const auto rows = exec(connection_,
                           std::string("SELECT ") + kReviewColumns +
                               " FROM reviews WHERE film_id=$1 ORDER BY id",
                           {std::to_string(filmId)});
    std::vector<Review> reviews;
    reviews.reserve(rows.size());
    for (const auto& row : rows) reviews.push_back(reviewFromRow(row));
    return reviews;
}

std::vector<Review> PostgresRepository::listReviewsByStatus(ReviewStatus status) const {
    const auto rows = exec(connection_,
                           std::string("SELECT ") + kReviewColumns +
                               " FROM reviews WHERE status=$1 ORDER BY id",
                           {toString(status)});
    std::vector<Review> reviews;
    reviews.reserve(rows.size());
    for (const auto& row : rows) reviews.push_back(reviewFromRow(row));
    return reviews;
}

Id PostgresRepository::createCollection(const Collection& collection) {
    const auto rows = exec(connection_,
                           "INSERT INTO collections(owner_id, title, is_public) VALUES ($1,$2,$3) "
                           "RETURNING id",
                           {std::to_string(collection.ownerId), collection.title,
                            collection.isPublic ? "true" : "false"});
    const Id id = idValue(rows.at(0), 0);
    for (std::size_t index = 0; index < collection.filmIds.size(); ++index) {
        exec(connection_,
             "INSERT INTO collection_films(collection_id, film_id, position) VALUES ($1,$2,$3)",
             {std::to_string(id), std::to_string(collection.filmIds[index]),
              std::to_string(index)});
    }
    return id;
}

void PostgresRepository::updateCollection(const Collection& collection) {
    exec(connection_,
         "UPDATE collections SET title=$2, is_public=$3 WHERE id=$1",
         {std::to_string(collection.id), collection.title,
          collection.isPublic ? "true" : "false"});
    exec(connection_, "DELETE FROM collection_films WHERE collection_id=$1",
         {std::to_string(collection.id)});
    for (std::size_t index = 0; index < collection.filmIds.size(); ++index) {
        exec(connection_,
             "INSERT INTO collection_films(collection_id, film_id, position) VALUES ($1,$2,$3)",
             {std::to_string(collection.id), std::to_string(collection.filmIds[index]),
              std::to_string(index)});
    }
}

std::optional<Collection> PostgresRepository::findCollection(Id id) const {
    const auto rows = exec(connection_,
                           "SELECT id, owner_id, title, is_public FROM collections WHERE id=$1",
                           {std::to_string(id)});
    if (rows.empty()) return std::nullopt;
    Collection collection;
    collection.id = idValue(rows[0], 0);
    collection.ownerId = idValue(rows[0], 1);
    collection.title = text(rows[0], 2);
    collection.isPublic = boolValue(rows[0], 3);
    const auto films = exec(connection_,
                            "SELECT film_id FROM collection_films WHERE collection_id=$1 ORDER BY position",
                            {std::to_string(id)});
    for (const auto& row : films) collection.filmIds.push_back(idValue(row, 0));
    return collection;
}

std::vector<Collection> PostgresRepository::listCollectionsByOwner(Id ownerId) const {
    const auto rows = exec(connection_,
                           "SELECT id FROM collections WHERE owner_id=$1 ORDER BY id",
                           {std::to_string(ownerId)});
    std::vector<Collection> collections;
    collections.reserve(rows.size());
    for (const auto& row : rows) {
        const auto collection = findCollection(idValue(row, 0));
        if (collection) collections.push_back(*collection);
    }
    return collections;
}

std::vector<Collection> PostgresRepository::listPublicCollections() const {
    const auto rows = exec(connection_,
                           "SELECT id FROM collections WHERE is_public=true ORDER BY id");
    std::vector<Collection> collections;
    collections.reserve(rows.size());
    for (const auto& row : rows) {
        const auto collection = findCollection(idValue(row, 0));
        if (collection) collections.push_back(*collection);
    }
    return collections;
}

void PostgresRepository::appendHistory(const WatchEvent& event) {
    exec(connection_,
         "INSERT INTO watch_history(user_id, film_id, watched_at) VALUES ($1,$2,$3)",
         {std::to_string(event.userId), std::to_string(event.filmId),
          std::to_string(event.watchedAt)});
}

std::vector<WatchEvent> PostgresRepository::listHistory(Id userId) const {
    const auto rows = exec(connection_,
                           "SELECT film_id, watched_at FROM watch_history WHERE user_id=$1 "
                           "ORDER BY watched_at DESC, id DESC",
                           {std::to_string(userId)});
    std::vector<WatchEvent> history;
    history.reserve(rows.size());
    for (const auto& row : rows) {
        history.push_back(WatchEvent{userId, idValue(row, 0), clockValue(row, 1)});
    }
    return history;
}

void PostgresRepository::clearHistory(Id userId) {
    exec(connection_, "DELETE FROM watch_history WHERE user_id=$1", {std::to_string(userId)});
}

void PostgresRepository::savePreferences(Id userId, const std::vector<std::string>& genres) {
    exec(connection_,
         "INSERT INTO preferences(user_id, genres) VALUES ($1,$2) "
         "ON CONFLICT (user_id) DO UPDATE SET genres=EXCLUDED.genres",
         {std::to_string(userId), listValue(genres)});
}

std::vector<std::string> PostgresRepository::loadPreferences(Id userId) const {
    const auto rows = exec(connection_, "SELECT genres FROM preferences WHERE user_id=$1",
                           {std::to_string(userId)});
    if (rows.empty()) return {};
    return parseList(text(rows[0], 0));
}

void PostgresRepository::saveFeedback(Id userId, Id filmId, bool liked) {
    exec(connection_,
         "INSERT INTO recommendation_feedback(user_id, film_id, liked) VALUES ($1,$2,$3) "
         "ON CONFLICT (user_id, film_id) DO UPDATE SET liked=EXCLUDED.liked",
         {std::to_string(userId), std::to_string(filmId), liked ? "true" : "false"});
}

std::optional<bool> PostgresRepository::loadFeedback(Id userId, Id filmId) const {
    const auto rows = exec(connection_,
                           "SELECT liked FROM recommendation_feedback WHERE user_id=$1 AND film_id=$2",
                           {std::to_string(userId), std::to_string(filmId)});
    if (rows.empty()) return std::nullopt;
    return boolValue(rows[0], 0);
}

}  // namespace kino
