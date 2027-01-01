# Указатель экспериментов

**[English](LAB.md) · [Главная](README.ru.md) · [Запуск](docs/README.ru.md) · [Модели](MODELS.ru.md) · [C++ и HIP](PATCHES.ru.md) · [Замеры](RESULTS.ru.md) · [Архив](ARCHIVE.ru.md)**

В [замерах](RESULTS.ru.md) собраны текущие результаты API. В [списке патчей](PATCHES.ru.md) указаны изменения для каждой сборки. Здесь также есть ранние контрольные запуски, неудачные варианты и тесты отдельных ядер. Приросты на разных заданиях нельзя складывать. Пометка EN ведёт к материалу на английском.

[Протоколы](#протоколы) · [Проверка черновиков](#проверка-черновиков) · [Загрузка и обмен данными](#загрузка-и-обмен-данными) · [DeepSeek](#deepseek) · [Qwen4 и Qwen3.8](#qwen4-и-qwen38) · [GLM-5.3 Flash](#glm-53-flash) · [Архивные профили](#архивные-профили)

## Протоколы

- [Полный набор патчей на одной паре GPU](experiments/engine-pairs/README.ru.md)
- [Текущий тест API на ответах по 320 токенов (EN)](experiments/verified-drafts/api/README.md)
- [Время до видимого текста при смене ветки диалога](experiments/dialogue/README.ru.md)
- [Ранний тест API на восьми моделях](experiments/serving/README.ru.md)
- [Затраты на чтение потока в C++, Rust и Python (EN)](experiments/stream-languages/README.md)
- [Уровни рассуждения по движкам (EN)](experiments/effort/README.md)

## Проверка черновиков

- [Как модели проверяют подсказки для инструментов и правок](experiments/verified-drafts/README.ru.md)
- [Предсказание значений по предыдущим полям](experiments/field-transfer/README.ru.md)
- [Повторяющиеся правки в исходном коде](experiments/edit-cursor/README.ru.md)
- [Повторное использование строк при семплировании](experiments/sampled-rows/README.ru.md)

## Загрузка и обмен данными

- [Чтение своей части строк экспертов на каждом узле](experiments/fast-start/README.ru.md)
- [Параллельное чтение экспертов Flash Next Q2](experiments/paired-rows/README.ru.md)
- [Распределение чтения весов Qwen между двумя SSD](experiments/paired-rows/mixed.ru.md)
- [Чтение весов во время обмена между GPU](experiments/read-ahead/README.ru.md)
- [Как повторить сравнение с опережающим чтением (EN)](experiments/read-ahead/METHOD.md)
- [Малые и большие сообщения RDMA на одной линии USB4](experiments/strix-control/README.ru.md)
- [Опрос очереди приёма в C++ и Rust (EN)](experiments/rdma-ready/README.md)

<details>
<summary>Экономия времени RDMA при разных размерах сообщения</summary>

[![Экономия времени RDMA при разных размерах сообщения](assets/strix-rdma-ru-vf50c92087eff.svg)](experiments/strix-control/README.ru.md)

</details>

## DeepSeek

<!-- current-api -->
[Основной замер API](models/deepseek-v41-flash/) · **42,68 ток/с** по медиане 20 ответов. [Обмен между GPU](experiments/deepseek-overlap/README.ru.md) · [Выборка и первый токен](experiments/deepseek-overlap/SAMPLING.ru.md).
<!-- /current-api -->

- [Предсказание и проверка очередной правки](experiments/repeated-edits/README.ru.md)
- [Совмещение обмена данными с вычислениями](experiments/block-schedule/README.ru.md)
- [Совместное чтение с двух SSD](experiments/paired-load/README.ru.md)
- [Пропуск строк другого узла при загрузке (EN)](experiments/deepseek-load/README.md)
- [Передача частей блока FFN](experiments/deepseek-overlap/README.ru.md)
- [Семплирование и ожидание первого токена](experiments/deepseek-overlap/SAMPLING.ru.md)
- [Опережающее чтение для общей проекции FFN](experiments/deepseek-overlap/mid/README.ru.md)
- [Разбиение проекции на словарь](experiments/deepseek-overlap/vocab/README.ru.md)
- [Совмещение раздельной передачи и опережающего чтения](experiments/deepseek-overlap/combined/README.ru.md)
- [Ширина черновика и длинные ответы](experiments/deepseek-projections/README.ru.md)
- [Чтение знаковых битов на Radeon 8060S](experiments/deepseek-projections/signs/README.ru.md)
- [Выбор ядра по слою](experiments/deepseek-projections/signs/dispatch/README.ru.md)
- [Стоимость поиска по таблице IQ3_XXS](experiments/deepseek-projections/signs/iq3/README.ru.md)
- [Исходная скорость API и нагрузка GPU](experiments/deepseek-pair/README.ru.md)
- [Восемь задач на исправление кода со скрытыми тестами (EN)](experiments/repair/README.md)

## Qwen4 и Qwen3.8

- [Сколько токенов DFlash2 проверять за раз (EN)](experiments/gufo-width/README.md)
- [Блоки GPU в ожидании другой станции (EN)](experiments/gufo-cover/README.md)
- [Ответы до 2048 токенов](experiments/gufo-cover/long/README.ru.md)
- [Чтение весов в отдельном потоке (EN)](experiments/gufo-prefetch/README.md)
- [Группировка строк проекции Q8 (EN)](experiments/q8-rows/README.md)
- [Выбор весов Gufo для опережающего чтения (EN)](experiments/read-ahead/gufo/README.md)
- [Объём чтения для Flash Next (EN)](experiments/read-ahead/payload/README.md)
- [Затраты на проверку DFlash на паре (EN)](experiments/read-ahead/price/README.md)
- [Передача весов Qwen3.8 27B (EN)](experiments/read-ahead/dense/README.md)
- [Варианты запуска ядер Qwen3.8 27B (EN)](experiments/read-ahead/sliced/README.md)
- [Замеры Q5_K по размерам матриц (EN)](experiments/read-ahead/sliced/RESULTS.md)
- [Замеры IQ4_XS по размерам матриц (EN)](experiments/read-ahead/sliced/IQ4.md)

## GLM-5.3 Flash

- [Однократное чтение крупных тензоров](experiments/striped-load/README.ru.md)
- [Разбиение последнего блока запроса](experiments/prompt-partition/README.ru.md)
- [Ядра Q6_K отдельно и в полной модели (EN)](experiments/glm-q6/README.md)
- [Длина черновика, скорость и проверка рассуждений (EN)](experiments/glm-prefix/README.md)
- [Опережающее чтение в Laguna (EN)](experiments/read-ahead/laguna/README.md)

## Архивные профили

[Конфигурации и ограничения](ARCHIVE.ru.md)

- [GLM-5.4 · параллельная загрузка и API](experiments/paired-upload/README.ru.md)
- [GLM-5.4 · блоки вычислений разреженных экспертов](experiments/expert-tiles/README.ru.md)
- [GLM-5.4 · код с повторяющимися фрагментами](experiments/verified-edits/README.ru.md)
- [GLM-5.4 · структурированные записи](experiments/record-drafts/README.ru.md)
- [GLM-5.4 · повторное использование истории](experiments/loop-history/README.ru.md)
- [GLM-5.4 · проверка масок внимания](experiments/hidden-kv/README.ru.md)
- [GLM · повторы и ошибки вызова инструментов в разных версиях](experiments/decoding-loops/README.ru.md)
- [397B · точность плотной проекции (EN)](experiments/q397-dense/README.md)
- [397B · маршрутизация и DFlash (EN)](experiments/q397-router/README.md)
- [397B · кэширование графов (EN)](experiments/dflash-graphs/README.md)
- [397B · плотные ядра Q8_0 (EN)](experiments/q8-0/README.md)
- [397B · проекции экспертов IQ3_S (EN)](experiments/iq3-s/README.md)
- [MiniMax · графы вычислений для каждой длины черновика (EN)](experiments/minimax-graphs/README.md)

[Показания датчиков](bench/SENSORS.md) · [Инструменты](native/) · [Версии движков](engines/lock.json)
