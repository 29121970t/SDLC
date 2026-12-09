#include <gtest/gtest.h>

#include "kinovector/in_memory_repository.hpp"
#include "kinovector/services.hpp"

namespace {

using namespace kino;

class CoreTest : public ::testing::Test {
protected:
    InMemoryRepository repository;
    AuthService auth{repository};
    CatalogService catalog{repository};
    RatingService ratings{repository};
    ReviewService reviews{repository};
    CollectionService collections{repository};
    HistoryService history{repository};
    RecommendationService recommendations{repository};

    Id viewer{};
    Id admin{};
    Id moderator{};
    Id critic{};
    Id film1{};
    Id film2{};
    Id film3{};

    void SetUp() override {
        viewer = auth.registerUser("viewer@test.local", "Viewer");
        admin = auth.registerUser("admin@test.local", "Admin", Role::Admin);
        moderator = auth.registerUser("moderator@test.local", "Moderator", Role::Moderator);
        critic = auth.registerUser("critic@test.local", "Critic");

        film1 = catalog.addFilm(Film{0, "Alpha", 2010, {"sci-fi", "thriller"},
                                     {"Leonardo"}, {"Nolan"}, "First film", 0.0, 0});
        film2 = catalog.addFilm(Film{0, "Beta", 2015, {"sci-fi", "drama"},
                                     {"Matthew"}, {"Nolan"}, "Second film", 0.0, 0});
        film3 = catalog.addFilm(Film{0, "Gamma", 2020, {"comedy"},
                                     {"Audrey"}, {"Jeunet"}, "Third film", 0.0, 0});
    }
};

TEST_F(CoreTest, AuthRejectsDuplicateEmail) {
    EXPECT_THROW(auth.registerUser("viewer@test.local", "Duplicate"), std::runtime_error);
    EXPECT_EQ(auth.login("viewer@test.local")->id, viewer);
    EXPECT_EQ(repository.userCount(), 4u);
}

TEST_F(CoreTest, SearchMatchesTitleActorDirectorAndGenre) {
    SearchQuery byDirector;
    byDirector.text = "nolan";
    EXPECT_EQ(catalog.search(byDirector).total, 2);

    SearchQuery byActor;
    byActor.text = "matthew";
    const auto actorResult = catalog.search(byActor);
    ASSERT_EQ(actorResult.total, 1);
    EXPECT_EQ(actorResult.items.front().title, "Beta");

    SearchQuery byGenre;
    byGenre.genres = {"sci-fi"};
    EXPECT_EQ(catalog.search(byGenre).total, 2);

    SearchQuery byYear;
    byYear.yearFrom = 2015;
    EXPECT_EQ(catalog.search(byYear).total, 2);

    SearchQuery sorted;
    sorted.sort = SortOrder::Title;
    const auto sortedResult = catalog.search(sorted);
    ASSERT_EQ(sortedResult.total, 3);
    EXPECT_EQ(sortedResult.items.front().title, "Alpha");
}

TEST_F(CoreTest, SearchPaginatesAndValidates) {
    SearchQuery query;
    query.sort = SortOrder::Title;
    query.page = 2;
    query.pageSize = 1;
    const auto result = catalog.search(query);
    ASSERT_EQ(result.items.size(), 1u);
    EXPECT_EQ(result.items.front().title, "Beta");
    EXPECT_EQ(result.total, 3);

    SearchQuery invalidPage;
    invalidPage.page = 0;
    EXPECT_THROW(catalog.search(invalidPage), std::invalid_argument);

    SearchQuery invalidRange;
    invalidRange.yearFrom = 2020;
    invalidRange.yearTo = 2000;
    EXPECT_THROW(catalog.search(invalidRange), std::invalid_argument);
}

TEST_F(CoreTest, RatingRecalculatesAverageAndUpserts) {
    ratings.rate(viewer, film1, 8, 100);
    auto film = repository.findFilm(film1);
    ASSERT_TRUE(film.has_value());
    EXPECT_DOUBLE_EQ(film->averageRating, 8.0);
    EXPECT_EQ(film->ratingCount, 1);

    ratings.rate(viewer, film1, 4, 200);
    film = repository.findFilm(film1);
    EXPECT_DOUBLE_EQ(film->averageRating, 4.0);
    EXPECT_EQ(film->ratingCount, 1);

    ratings.rate(critic, film1, 10, 300);
    film = repository.findFilm(film1);
    EXPECT_DOUBLE_EQ(film->averageRating, 7.0);
    EXPECT_EQ(film->ratingCount, 2);
}

TEST_F(CoreTest, RatingRejectsOutOfRange) {
    EXPECT_THROW(ratings.rate(viewer, film1, 0), std::invalid_argument);
    EXPECT_THROW(ratings.rate(viewer, film1, 11), std::invalid_argument);
    EXPECT_THROW(ratings.rate(999, film1, 5), std::runtime_error);
}

TEST_F(CoreTest, ReviewLifecycleAndModeration) {
    const Id reviewId = reviews.create(
        viewer, film1, "This is a sufficiently long review body for the test.", false, 100);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Draft);

    reviews.submit(reviewId);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Pending);
    EXPECT_THROW(reviews.moderate(viewer, reviewId, true), std::runtime_error);

    reviews.moderate(moderator, reviewId, true);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Published);
    EXPECT_EQ(reviews.publishedForFilm(film1).size(), 1u);

    reviews.archive(moderator, reviewId);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Archived);
    EXPECT_THROW(reviews.archive(moderator, reviewId), std::logic_error);
}

TEST_F(CoreTest, ReviewRejectsInvalidBody) {
    EXPECT_THROW(reviews.create(viewer, film1, "short", false), std::invalid_argument);
    EXPECT_THROW(reviews.create(viewer, film1, std::string(2001, 'x'), false),
                 std::invalid_argument);
}

TEST_F(CoreTest, ReportsReturnPublishedReviewToModeration) {
    const Id reviewId = reviews.create(
        viewer, film1, "This is a sufficiently long review body for the test.", false, 100);
    reviews.submit(reviewId);
    reviews.moderate(moderator, reviewId, true);

    reviews.report(critic, reviewId);
    reviews.report(moderator, reviewId);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Published);

    reviews.report(admin, reviewId);
    EXPECT_EQ(reviews.get(reviewId)->status, ReviewStatus::Pending);
    EXPECT_EQ(reviews.get(reviewId)->reportCount, 3);

    EXPECT_THROW(reviews.report(viewer, reviewId), std::runtime_error);
}

TEST_F(CoreTest, CollectionOwnershipAndPublicity) {
    const Id collectionId = collections.create(viewer, "Favorites", false);
    collections.addFilm(viewer, collectionId, film1);
    collections.addFilm(viewer, collectionId, film1);
    collections.addFilm(viewer, collectionId, film2);

    auto collection = collections.get(collectionId);
    ASSERT_TRUE(collection.has_value());
    EXPECT_EQ(collection->filmIds.size(), 2u);
    EXPECT_TRUE(collections.publicCollections().empty());

    EXPECT_THROW(collections.addFilm(critic, collectionId, film3), std::runtime_error);

    collections.removeFilm(viewer, collectionId, film1);
    collections.setPublic(viewer, collectionId, true);
    EXPECT_EQ(collections.get(collectionId)->filmIds.size(), 1u);
    EXPECT_EQ(collections.publicCollections().size(), 1u);
}

TEST_F(CoreTest, HistoryRecordsAndClears) {
    history.record(viewer, film1, 100);
    history.record(viewer, film2, 200);
    EXPECT_EQ(history.list(viewer).size(), 2u);
    EXPECT_EQ(history.list(viewer).front().filmId, film2);

    history.clear(viewer);
    EXPECT_TRUE(history.list(viewer).empty());
}

TEST_F(CoreTest, RecommendationsExcludeRatedAndExplain) {
    repository.savePreferences(viewer, {"sci-fi", "thriller"});
    ratings.rate(viewer, film1, 9, 100);

    const auto items = recommendations.recommend(viewer, 10);
    ASSERT_FALSE(items.empty());
    for (const auto& item : items) {
        EXPECT_NE(item.filmId, film1);
        EXPECT_FALSE(item.explanation.empty());
    }
}

TEST_F(CoreTest, RecommendationsColdStartFallsBackToPopular) {
    const auto items = recommendations.recommend(critic, 2);
    ASSERT_EQ(items.size(), 2u);
    EXPECT_NE(items.front().explanation.find("Популярный"), std::string::npos);
}

TEST_F(CoreTest, FeedbackRemovesDislikedFilm) {
    repository.savePreferences(viewer, {"sci-fi"});
    recommendations.feedback(viewer, film2, false);

    const auto items = recommendations.recommend(viewer, 10);
    for (const auto& item : items) {
        EXPECT_NE(item.filmId, film2);
    }
}

TEST_F(CoreTest, DigestContainsRecommendations) {
    DigestService digest(repository, recommendations);
    repository.savePreferences(viewer, {"sci-fi"});
    const auto weekly = digest.weekly(viewer);
    EXPECT_FALSE(weekly.subject.empty());
    EXPECT_FALSE(weekly.items.empty());
    EXPECT_LE(weekly.items.size(), 5u);
}

TEST_F(CoreTest, AdminImportAndRoleCheck) {
    StubTmdbClient tmdb;
    tmdb.add("42", Film{0, "Delta", 2021, {"adventure"}, {"Actor"}, {"Director"}, "Imported",
                        0.0, 0});
    AdminService adminService(repository, tmdb);

    const Id imported = adminService.importFromTmdb(admin, "42");
    const auto film = repository.findFilm(imported);
    ASSERT_TRUE(film.has_value());
    EXPECT_EQ(film->title, "Delta");

    const Id again = adminService.importFromTmdb(admin, "42");
    EXPECT_EQ(again, imported);
    EXPECT_EQ(repository.filmCount(), 4u);

    EXPECT_THROW(adminService.importFromTmdb(viewer, "42"), std::runtime_error);
    EXPECT_THROW(adminService.createFilm(viewer, Film{0, "Epsilon", 2022, {}, {}, {}, "", 0, 0}),
                 std::runtime_error);
}

}  // namespace
