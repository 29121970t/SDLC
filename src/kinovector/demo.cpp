#include "kinovector/demo.hpp"

#include "kinovector/services.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace kino {
namespace {

std::string ratingText(double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(1) << value;
    return stream.str();
}

std::string filmTitle(const KinoRepository& repository, Id filmId) {
    const auto film = repository.findFilm(filmId);
    return film ? film->title : "неизвестный фильм";
}

std::string utf8Prefix(const std::string& value, std::size_t maxSymbols) {
    std::size_t symbols = 0;
    std::size_t index = 0;
    while (index < value.size() && symbols < maxSymbols) {
        const unsigned char c = static_cast<unsigned char>(value[index]);
        std::size_t length = 1;
        if ((c & 0x80) == 0x00) {
            length = 1;
        } else if ((c & 0xE0) == 0xC0) {
            length = 2;
        } else if ((c & 0xF0) == 0xE0) {
            length = 3;
        } else if ((c & 0xF8) == 0xF0) {
            length = 4;
        }
        index += length;
        ++symbols;
    }
    return value.substr(0, std::min(index, value.size()));
}

Id ensureUser(AuthService& auth, const std::string& email, const std::string& name, Role role) {
    if (const auto user = auth.login(email)) return user->id;
    return auth.registerUser(email, name, role);
}

void seedCatalog(CatalogService& catalog, const KinoRepository& repository) {
    if (!repository.listFilms().empty()) return;
    catalog.addFilm(Film{0, "Начало", 2010, {"фантастика", "триллер"},
                         {"Леонардо ДиКаприо", "Джозеф Гордон-Левитт"},
                         {"Кристофер Нолан"},
                         "Вор проникает в сны, чтобы украсть идею и вернуть героя домой.", 0.0, 0});
    catalog.addFilm(Film{0, "Интерстеллар", 2014, {"фантастика", "драма"},
                         {"Мэттью Макконахи", "Энн Хэтэуэй"},
                         {"Кристофер Нолан"},
                         "Команда ищет новый дом для человечества у далёкой звезды.", 0.0, 0});
    catalog.addFilm(Film{0, "Матрица", 1999, {"фантастика", "боевик"},
                         {"Киану Ривз", "Лоуренс Фишберн"},
                         {"Лана Вачовски", "Лилли Вачовски"},
                         "Программист узнаёт, что привычный мир является симуляцией.", 0.0, 0});
    catalog.addFilm(Film{0, "Амели", 2001, {"мелодрама", "комедия"},
                         {"Одри Тоту", "Матьё Кассовиц"},
                         {"Жан-Пьер Жене"},
                         "Девушка тайно помогает окружающим найти счастье.", 0.0, 0});
    catalog.addFilm(Film{0, "Паразиты", 2019, {"драма", "триллер"},
                         {"Сон Кан Хо", "Чхве У Шик"},
                         {"Пон Джун Хо"},
                         "Бедная семья постепенно проникает в дом богатых людей.", 0.0, 0});
    catalog.addFilm(Film{0, "Унесённые призраками", 2001, {"аниме", "фэнтези"},
                         {"Руми Хии", "Мию Ирино"},
                         {"Хаяо Миядзаки"},
                         "Девочка попадает в мир духов и ищет способ спасти родителей.", 0.0, 0});
}

void printFilms(const std::vector<Film>& films, std::ostream& out) {
    for (const auto& film : films) {
        out << "  - " << film.title << " (" << film.year << "), рейтинг "
            << ratingText(film.averageRating) << ", жанры: " << join(film.genres, ',') << "\n";
    }
}

}  // namespace

void runDemo(KinoRepository& repository, std::ostream& out) {
    AuthService auth(repository);
    CatalogService catalog(repository);
    RatingService ratings(repository);
    ReviewService reviews(repository);
    CollectionService collections(repository);
    HistoryService history(repository);
    RecommendationService recommendations(repository);
    DigestService digest(repository, recommendations);

    StubTmdbClient tmdb;
    tmdb.add("438631", Film{0, "Дюна", 2021, {"фантастика", "приключения"},
                            {"Тимоти Шаламе", "Ребекка Фергюсон"},
                            {"Дени Вильнёв"},
                            "Наследник древнего дома прибывает на пустынную планету.", 0.0, 0});
    AdminService admin(repository, tmdb);

    seedCatalog(catalog, repository);

    const Id viewer = ensureUser(auth, "viewer@kinovector.local", "Зритель", Role::Viewer);
    const Id moderator = ensureUser(auth, "moderator@kinovector.local", "Модератор", Role::Moderator);
    const Id adminId = ensureUser(auth, "admin@kinovector.local", "Администратор", Role::Admin);
    const Id critic1 = ensureUser(auth, "critic1@kinovector.local", "Критик 1", Role::Viewer);
    const Id critic2 = ensureUser(auth, "critic2@kinovector.local", "Критик 2", Role::Viewer);
    const Id critic3 = ensureUser(auth, "critic3@kinovector.local", "Критик 3", Role::Viewer);

    const auto films = repository.listFilms();
    if (films.size() < 3) throw std::runtime_error("demo requires at least three films");
    const Id inception = films[0].id;
    const Id interstellar = films[1].id;
    const Id matrix = films[2].id;

    out << "=== КиноВектор: демонстрация основного функционала ===\n\n";

    repository.savePreferences(viewer, {"фантастика", "триллер"});
    out << "1. Онбординг предпочтений\n";
    out << "  Выбраны жанры: фантастика, триллер\n\n";

    SearchQuery genreQuery;
    genreQuery.genres = {"фантастика"};
    genreQuery.sort = SortOrder::Rating;
    out << "2. Поиск с фильтром по жанру «фантастика»\n";
    printFilms(catalog.search(genreQuery).items, out);
    out << "\n";

    SearchQuery actorQuery;
    actorQuery.text = "Нолан";
    out << "3. Поиск по режиссёру «Нолан»\n";
    printFilms(catalog.search(actorQuery).items, out);
    out << "\n";

    out << "4. Оценки фильмов\n";
    ratings.rate(viewer, inception, 9, nowEpoch());
    ratings.rate(viewer, interstellar, 8, nowEpoch());
    ratings.rate(viewer, matrix, 7, nowEpoch());
    for (Id filmId : {inception, interstellar, matrix}) {
        const auto film = repository.findFilm(filmId);
        out << "  - " << film->title << ": средний рейтинг "
            << ratingText(film->averageRating) << " (" << film->ratingCount << " оценок)\n";
    }
    out << "\n";

    out << "5. История просмотров\n";
    history.record(viewer, inception, nowEpoch());
    history.record(viewer, interstellar, nowEpoch());
    for (const auto& event : history.list(viewer)) {
        out << "  - " << filmTitle(repository, event.filmId) << "\n";
    }
    out << "\n";

    out << "6. Рецензия и модерация\n";
    const Id reviewId = reviews.create(
        viewer, inception,
        "Сильный фильм с многослойным сюжетом и запоминающимся финалом, который хочется обсудить.",
        false, nowEpoch());
    reviews.submit(reviewId);
    reviews.moderate(moderator, reviewId, true);
    out << "  - Рецензия опубликована: " << utf8Prefix(reviews.get(reviewId)->body, 40) << "...\n";
    reviews.report(critic1, reviewId);
    reviews.report(critic2, reviewId);
    reviews.report(critic3, reviewId);
    out << "  - После трёх жалоб состояние: "
        << toString(reviews.get(reviewId)->status) << "\n\n";

    out << "7. Подборки\n";
    const Id collectionId = collections.create(viewer, "Лучшее за вечер", true);
    collections.addFilm(viewer, collectionId, inception);
    collections.addFilm(viewer, collectionId, interstellar);
    const auto collection = collections.get(collectionId);
    out << "  - Подборка «" << collection->title << "»: "
        << collection->filmIds.size() << " фильма, публичная: "
        << (collection->isPublic ? "да" : "нет") << "\n\n";

    out << "8. Персональные рекомендации\n";
    for (const auto& item : recommendations.recommend(viewer, 3)) {
        out << "  - " << filmTitle(repository, item.filmId) << ": score "
            << ratingText(item.score) << ", объяснение: " << item.explanation << "\n";
    }
    out << "\n";

    out << "9. Еженедельный дайджест\n";
    const auto weekly = digest.weekly(viewer);
    out << "  - " << weekly.subject << ": " << weekly.items.size() << " рекомендаций\n\n";

    out << "10. Импорт метаданных TMDB по ID\n";
    const Id imported = admin.importFromTmdb(adminId, "438631");
    out << "  - Импортирован фильм: " << filmTitle(repository, imported) << "\n";
    out << "  - Всего фильмов в каталоге: " << repository.listFilms().size() << "\n\n";

    out << "=== Демонстрация завершена ===\n";
}

}  // namespace kino
