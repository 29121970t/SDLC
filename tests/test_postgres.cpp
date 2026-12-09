#include <gtest/gtest.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#ifdef KINOVECTOR_WITH_POSTGRES
#include "kinovector/postgres_repository.hpp"
#include "kinovector/services.hpp"
#endif

#ifndef KINOVECTOR_SOURCE_DIR
#define KINOVECTOR_SOURCE_DIR "."
#endif

namespace {

#ifdef KINOVECTOR_WITH_POSTGRES

std::string readFile(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open " + path);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

TEST(PostgresRepository, EndToEndRoundTrip) {
    const char* dsn = std::getenv("KINOVECTOR_TEST_DSN");
    if (!dsn || std::string(dsn).empty()) {
        GTEST_SKIP() << "KINOVECTOR_TEST_DSN is not set";
    }

    using namespace kino;
    PostgresRepository repository(dsn);
    repository.applySchema(readFile(std::string(KINOVECTOR_SOURCE_DIR) + "/db/schema.sql"));
    repository.resetData();

    AuthService auth(repository);
    CatalogService catalog(repository);
    RatingService ratings(repository);
    ReviewService reviews(repository);
    CollectionService collections(repository);
    HistoryService history(repository);
    RecommendationService recommendations(repository);

    const Id viewer = auth.registerUser("pg-viewer@test.local", "Viewer");
    const Id moderator = auth.registerUser("pg-moderator@test.local", "Moderator", Role::Moderator);
    const Id admin = auth.registerUser("pg-admin@test.local", "Admin", Role::Admin);

    const Id film1 = catalog.addFilm(Film{0, "Alpha", 2010, {"sci-fi", "thriller"},
                                          {"Leonardo"}, {"Nolan"}, "First", 0.0, 0});
    const Id film2 = catalog.addFilm(Film{0, "Beta", 2015, {"sci-fi", "drama"},
                                          {"Matthew"}, {"Nolan"}, "Second", 0.0, 0});

    ratings.rate(viewer, film1, 9, 100);
    EXPECT_DOUBLE_EQ(repository.findFilm(film1)->averageRating, 9.0);

    const Id reviewId = reviews.create(
        viewer, film1, "This is a sufficiently long review body for the test.", false, 100);
    reviews.submit(reviewId);
    reviews.moderate(moderator, reviewId, true);
    EXPECT_EQ(reviews.publishedForFilm(film1).size(), 1u);

    const Id collectionId = collections.create(viewer, "Favorites", true);
    collections.addFilm(viewer, collectionId, film1);
    collections.addFilm(viewer, collectionId, film2);
    EXPECT_EQ(collections.publicCollections().size(), 1u);

    history.record(viewer, film1, 100);
    history.record(viewer, film2, 200);
    EXPECT_EQ(history.list(viewer).size(), 2u);
    history.clear(viewer);
    EXPECT_TRUE(history.list(viewer).empty());

    repository.savePreferences(viewer, {"sci-fi", "thriller"});
    EXPECT_EQ(repository.loadPreferences(viewer).size(), 2u);

    recommendations.feedback(viewer, film2, false);
    const auto recs = recommendations.recommend(viewer, 10);
    for (const auto& item : recs) {
        EXPECT_NE(item.filmId, film2);
    }

    StubTmdbClient tmdb;
    tmdb.add("7", Film{0, "Gamma", 2020, {"comedy"}, {"Audrey"}, {"Jeunet"}, "Imported", 0.0, 0});
    AdminService adminService(repository, tmdb);
    const Id imported = adminService.importFromTmdb(admin, "7");
    EXPECT_EQ(repository.findFilm(imported)->title, "Gamma");
}

#else

TEST(PostgresRepository, Disabled) {
    GTEST_SKIP() << "built without libpq";
}

#endif

}  // namespace
