# Эксперименты

[Обзор](README.ru.md) · [Модели](MODELS.ru.md) · [Замеры](RESULTS.md) · [Эксперименты](LAB.ru.md) · [Архив](ARCHIVE.md) · [English](LAB.md)

## Проверка черновика на двух GPU

[Патчи C++, замеры и повторение теста](experiments/verified-drafts/README.ru.md)

## Чтение весов во время обмена между GPU

[Сравнение профилей](experiments/read-ahead/README.ru.md) · [Патчи и запуск](experiments/read-ahead/METHOD.md) · [Все замеры](experiments/read-ahead/runs.json)

## DeepSeek

[Повторяющиеся правки](experiments/repeated-edits/README.ru.md) · [Прогноз на C++](experiments/repeated-edits/rewrite.hpp) · [85 пар ответов](experiments/repeated-edits/deepseek.json) · [56 замеров движка](experiments/repeated-edits/results/deepseek.json)

В прошлых сериях отдельно измерили [прогноз полей](experiments/field-transfer/README.ru.md), [совместное чтение весов](experiments/paired-load/README.ru.md) и [порядок обмена](experiments/block-schedule/README.ru.md).

<!-- current-api -->
[Текущий API](models/deepseek-v41-flash/) · **42,68 ток/с** по медиане 20 ответов. [Обмен между GPU](experiments/deepseek-overlap/README.ru.md) · [Выборка и первый токен](experiments/deepseek-overlap/SAMPLING.ru.md).
<!-- /current-api -->

[Длинные ответы и тесты ядер](experiments/deepseek-projections/README.ru.md) · На 24 парах по 1 024 токена выбор длины черновика дал **44,88 → 45,72 ток/с**. Все 24 пары ответов совпали.

[Исходная сборка и профиль GPU](experiments/deepseek-pair/README.ru.md) · **39,54 ток/с** по медиане, замеры по 131 циклу проверки на каждой GPU.

[![Результат по каждой задаче и уровню рассуждения](assets/repair.svg)](experiments/repair/)

[Исправление кода](experiments/repair/) · Модель получала неисправную функцию JavaScript и требования к результату. Тесты оставались скрытыми. Проверили 35 ответов в изолированных средах WebAssembly.

- [DeepSeek 1214 и чтение весов](experiments/deepseek-load/) — каждая станция прочитала свою часть 46 080 диапазонов. Вместе они прочитали около 205 ГБ вместо 396 ГБ.

## Qwen4 35B

[![Скорости Qwen4 35B на повторных запусках](assets/rdma-repeats.svg)](experiments/rdma-ready/)

- [Qwen4 35B и обмен между GPU](experiments/gufo-cover/) — 20 блоков чтения вместо 40 дали **124,33 → 126,17 ток/с** за два раунда (+1,48%). В [отдельном опыте с Q8](experiments/q8-rows/) получили +0,69% и 10 побед из 20.
- [Предварительное чтение на Qwen4](experiments/gufo-prefetch/) проверили в семи режимах. С контрольной серией совпали все 234 ответа. Лучший результат по суммарному времени опередил исходный на 0,10%.
- [Сравнение восьми запусков Qwen4 35B](experiments/gufo-width/) показывает, как у обычной версии выросла медиана, хотя вся серия заняла больше времени. На Uncensored при повторе преимущество по медиане сократилось с **1,58% до 0,13%**. В папке есть патч и данные по каждому запросу.
- [Qwen4 35B, C++ и Rust внутри RDMA](experiments/rdma-ready/). В 11 сериях совпали **220 ответов**. Сначала лидировал C++, при повторе быстрее оказался Rust. Оставили штатный режим.

[Длинные ответы и повторный короткий тест](experiments/gufo-cover/long/README.ru.md#короткие-ответы-и-точность) · На длинных ответах Uncensored ускорилась на 1,99% относительно режима 0. На 320 токенах разница у обеих моделей меньше 1%. Во всех 288 сравнениях ответы совпали со штатной версией.

## GLM-5.3 Flash

- [Выбор длины черновика GLM](experiments/glm-prefix/) проверили на 160 ответах. Пик на Python составил **52,50 ток/с**. Режим 2 за обе серии дал **34,48 против 34,29 ток/с** и потерял одну задачу с размышлением. Сохранили исходный режим.
- [Плотные слои GLM в Q6_K](experiments/glm-q6/) ускорили два ядра HIP. Медианное время отдельной операции снизилось на **9,12%**. В двух парных сериях скорость модели выросла с **34,28 до 34,68 ток/с (+1,14%)**. Все 100 ответов на скорость после первого прогона совпали с контрольными. [Карта 32 замеров](assets/glm-q6.svg)

## Обмен между GPU

[![Экономия времени при прямых передачах](assets/strix-rdma-ru-vf50c92087eff.svg)](experiments/strix-control/README.ru.md)

[Кольцевой буфер Strix](experiments/strix-control/README.ru.md) · На 12 КиБ прямой обмен сократил медиану на **30,09%**. На 96 КиБ время выросло на **17,75%**. Проверили 17 280 обменов по одному каналу USB4 без модели.

## Сколько времени занимает обработка потока

[Восемь моделей через API на C++](experiments/serving/README.ru.md) · 150 ответов, медианы для кода и текста, число ответов от 50 ток/с. Влияние замены роутера проверили [на одном загруженном DeepSeek](experiments/stream-languages/#router-pair).

[![Время разбора ответа на четырёх моделях](assets/stream-languages.svg)](experiments/stream-languages/)

[Python, Rust и C++ на живых ответах четырёх моделей](experiments/stream-languages/) · Совпали все 80 ответов. C++ сэкономил **0,63–0,66 мс за весь ответ** при проверке границ потока. Устойчивой прибавки в токенах в секунду не было.

[DeepSeek на C++](experiments/stream-languages/deepseek-cpp.json) · 16 из 16 ответов совпали. Медиана 44,48 ток/с при прямом чтении и 44,59 с дополнительным разбором. Ускорение генерации не подтверждено.

[Настройки рассуждения для восьми моделей](experiments/effort/) · [Инструменты на C++](native/) · [Архив MiniMax и 397B](ARCHIVE.md)
