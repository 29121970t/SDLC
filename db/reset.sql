-- Полная очистка демонстрационных данных.
-- Используется интеграционными тестами и повторной демонстрацией.
TRUNCATE TABLE recommendation_feedback, preferences, watch_history, collection_films,
    collections, reviews, ratings, films, users RESTART IDENTITY CASCADE;
