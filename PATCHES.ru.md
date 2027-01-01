# Патчи C++ и HIP

**[English](PATCHES.md) · [Главная](README.ru.md) · [Запуск](docs/README.ru.md) · [Модели](MODELS.ru.md) · [Замеры](RESULTS.ru.md) · [Опыты](LAB.ru.md) · [Архив](ARCHIVE.ru.md)**

[Порядок патчей](#порядок-патчей-по-моделям) · [Время по задачам](#время-по-задачам) · [Диалоги](#история-диалога) · [Генерация](#генерация-токенов) · [Ввод](#обработка-запроса) · [Загрузка](#запуск) · [Проверка](#как-повторить)

## Порядок патчей по моделям

Сравнили движок до серии экспериментов с проверкой черновиков и основной профиль на той же паре GPU. Таблица учитывает **все 56 запросов** в каждой версии, включая ошибочные ответы. По времени открываются исходные данные. [Порядок запусков, интервалы и разбивка по заданиям](experiments/engine-pairs/README.ru.md).

<!-- patch-map -->
| Модель | Профиль | 56 запросов, с | Экономия |
| :-- | :-- | --: | --: |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) | `qwen4-uncensored-pair` | [92,84 → 88,34](experiments/engine-pairs/results/uncensored.json) | 4,84% |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) | `qwen4-gufo-pair` | [95,52 → 88,62](experiments/engine-pairs/results/a3b.json) | 7,22% |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) | `qwen-fast-pair` | [135,55 → 127,19](experiments/engine-pairs/results/flash-q2.json) | 6,17% |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) | `qwen-quality-pair` | [152,00 → 140,56](experiments/engine-pairs/results/flash-q4.json) | 7,53% |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | `glimmer-pair` | [359,91 → 205,37](experiments/engine-pairs/results/muse.json) | 42,94% |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) | `deepseek41-q2-pair` | [224,23 → 208,83](experiments/engine-pairs/results/deepseek.json) | 6,87% |
| [GLM-5.3 Flash](models/glm53-flash/) | `glm-pair` | [345,73 → 328,10](experiments/engine-pairs/results/glm.json) | 5,10% |
| [Qwen3.8 27B](models/qwen38-27b/) | `qwen-27b-pair` | [328,59 → 314,80](experiments/engine-pairs/results/dense.json) | 4,20% |

Раскройте модель, чтобы увидеть патчи в порядке применения. Профиль также готовит зависимости и копирует заголовочные файлы.

<details>
<summary>Qwen4 35B Uncensored · qwen4-uncensored-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [paired-rows/uncensored.patch](experiments/paired-rows/uncensored.patch)

[Все 56 пар](experiments/engine-pairs/results/uncensored.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>Qwen4 35B A3B · qwen4-gufo-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [sampled-rows/qwen.patch](experiments/sampled-rows/qwen.patch)
4. [paired-rows/a3b.patch](experiments/paired-rows/a3b.patch)
5. [edit-cursor/a3b.patch](experiments/edit-cursor/a3b.patch)

[Все 56 пар](experiments/engine-pairs/results/a3b.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>Qwen3.8 Flash Next Q2 · qwen-fast-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [paired-rows/rows.patch](experiments/paired-rows/rows.patch)
3. [edit-cursor/flash-q2.patch](experiments/edit-cursor/flash-q2.patch)

[Все 56 пар](experiments/engine-pairs/results/flash-q2.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>Qwen3.8 Flash Next Q4 · qwen-quality-pair</summary>

1. [verified-drafts/flash-q4.patch](experiments/verified-drafts/flash-q4.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [paired-rows/flash-q4.patch](experiments/paired-rows/flash-q4.patch)
4. [edit-cursor/flash-q4.patch](experiments/edit-cursor/flash-q4.patch)

[Все 56 пар](experiments/engine-pairs/results/flash-q4.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>Muse Glimmer 1.5 30B · glimmer-pair</summary>

1. [verified-drafts/muse.patch](experiments/verified-drafts/muse.patch)
2. [edit-cursor/muse.patch](experiments/edit-cursor/muse.patch)

[Все 56 пар](experiments/engine-pairs/results/muse.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>DeepSeek V4.1 Flash · deepseek41-q2-pair</summary>

1. [verified-drafts/deepseek.patch](experiments/verified-drafts/deepseek.patch)
2. [block-schedule/span.patch](experiments/block-schedule/span.patch)
3. [paired-load/relay.patch](experiments/paired-load/relay.patch)
4. [field-transfer/deepseek.patch](experiments/field-transfer/deepseek.patch)
5. [repeated-edits/deepseek.patch](experiments/repeated-edits/deepseek.patch)
6. [edit-cursor/deepseek.patch](experiments/edit-cursor/deepseek.patch)

[Все 56 пар](experiments/engine-pairs/results/deepseek.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>GLM-5.3 Flash · glm-pair</summary>

1. [verified-drafts/glm.patch](experiments/verified-drafts/glm.patch)
2. [prompt-partition/interval.patch](experiments/prompt-partition/interval.patch)
3. [striped-load/stripes.patch](experiments/striped-load/stripes.patch)
4. [field-transfer/glm.patch](experiments/field-transfer/glm.patch)
5. [edit-cursor/glm.patch](experiments/edit-cursor/glm.patch)

[Все 56 пар](experiments/engine-pairs/results/glm.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>

<details>
<summary>Qwen3.8 27B · qwen-27b-pair</summary>

1. [verified-drafts/dense.patch](experiments/verified-drafts/dense.patch)
2. [edit-cursor/dense.patch](experiments/edit-cursor/dense.patch)

[Все 56 пар](experiments/engine-pairs/results/dense.json) · [Подготовка исходников](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)

</details>
<!-- /patch-map -->

<!-- verified-preparation -->
**[Применить все патчи по имени модели](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)** · `native/build/prepare --profile glm-pair --out work/glm`
<!-- /verified-preparation -->

В [описании профилей](experiments/verified-drafts/profiles.json) перечислены все файлы, порядок и контрольные суммы. [Базовые патчи](MODELS.ru.md#изменения-в-исходных-движках) распределяют вычисления и обеспечивают обмен данными. Обе сравниваемые сборки уже используют две станции. Ранние одиночные замеры есть в [таблице API](RESULTS.ru.md).

## Время по задачам

Сложили время всех запросов восьми моделей, включая ошибочные ответы. Внутри пары обе сборки получали одинаковый запрос. Отрицательный процент означает сокращение ожидания. На сумму сильнее влияют долгие запросы. В [разбивке по моделям](experiments/engine-pairs/README.ru.md#на-каких-запросах-сэкономили-время) виден вклад каждой из них.

<!-- response-cost -->
| Задания | Пар | Пройдено в каждой сборке | До, с | После, с | Изменение времени |
| :-- | --: | --: | --: | --: | --: |
| Текст и код | 128 | 128 | 699,42 | 698,19 | -0,18% |
| Вызовы инструментов | 96 | 69 | 341,04 | 179,59 | -47,34% |
| Данные и правки | 112 | 92 | 356,67 | 294,13 | -17,53% |
| Длинные запросы | 32 | 32 | 304,79 | 297,40 | -2,42% |
| Короткие проверки | 80 | 38 | 32,45 | 32,49 | +0,14% |
| **Все задания** | 448 | 359 | 1734,37 | 1501,80 | -13,41% |
<!-- /response-cost -->

## История диалога

Для главных графиков используйте основной профиль без параметров `--branch-cache`, `--defer-short-forks` и `--defer-short-turns`. Для Muse сохраните `--read-ahead stride-draft` в обеих сборках. Для работы с несколькими ветками включите подходящий режим на **обеих станциях**. Кэш хранит контекст между запросами одного процесса. Лимит указан для каждой станции отдельно.

| Модель | При подготовке (`prepare`) | При запуске (`launch`) |
| :-- | :-- | :-- |
| DeepSeek V4.1 Flash | Без изменений | `--branch-cache 1` |
| Muse Glimmer 1.5 | [`--defer-short-forks`](experiments/dialogue/early-fork.patch) | `--read-ahead stride-draft --branch-cache 1` |
| Qwen3.8 Flash Next Q2 | [`--defer-short-turns`](experiments/dialogue/keep-on-switch/keep-on-switch.patch) | `--read-ahead line6 --branch-cache 2` |
| Qwen3.8 Flash Next Q4 | [`--defer-short-turns`](experiments/dialogue/keep-on-switch/keep-on-switch.patch) | `--read-ahead width-fixed --branch-cache 2` |

**Как отделить эффект кода от кэша.** У DeepSeek меняется только лимит памяти. У Muse сравните две сборки, задав обеим одинаковый лимит 1 ГиБ. [В этом тесте](experiments/dialogue/README.ru.md#возврат-к-ветке-с-1-гиб) патч Muse сократил время 72 запросов на 7,22%. Основную экономию дали две правки в начале файла.

У [Flash Next](experiments/dialogue/README.ru.md#flash-next-с-2-гиб) для проверки C++ оставьте по 2 ГиБ на каждом GPU у обеих сборок. Сравните отдельно ожидание на продолжениях и возвратах, затем полное время.

## Генерация токенов

Движок предлагает продолжение по контексту или недавней правке. Основная модель проверяет предложенные токены и продолжает с принятого префикса. Повтор аргументов инструмента может сэкономить гораздо больше вычислений, чем генерация нового текста. В таблице выше измерен весь набор патчей. Ниже есть отдельные опыты.

[Проверка черновика](experiments/verified-drafts/README.ru.md) · [Размер блока](experiments/block-schedule/README.ru.md) · [Прогноз полей](experiments/field-transfer/README.ru.md) · [Повторные правки](experiments/repeated-edits/README.ru.md) · [Правки рядом с курсором](experiments/edit-cursor/README.ru.md)

<details>
<summary>Время на верных ответах и вызовах инструментов</summary>

<!-- draft-summary -->
**Температура 0** · По одному активному запросу. Загрузка и прогрев исключены. Ускорение зависит от режима генерации и типа задачи.

**Muse Glimmer** выполнила 10 успешных запросов с инструментами за **27,52 с** вместо 137,50 с (5,00×). На всей серии из 56 запросов время сократилось на **42,9%**. Все ответы совпали с исходными, включая 8 ошибок.

| Модель | Пройдено | Время успешных запросов, с | Экономия | Генерация, т/с |
| :-- | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 48/56 | 305,26 → 194,56 | **36,3%** | 46,7 → 84,5 |
| Qwen3.8 27B | 42/56 | 288,54 → 275,79 | **4,4%** | 49,2 → 52,6 |
| Qwen3.8 Flash Next Q2 | 42/56 | 116,79 → 109,51 | **6,2%** | 129,6 → 143,5 |
| Qwen3.8 Flash Next Q4 | 47/56 | 146,84 → 135,43 | **7,8%** | 117,8 → 132,4 |
| Qwen4 35B A3B | 45/56 | 86,89 → 80,35 | **7,5%** | 191,6 → 215,6 |
| Qwen4 35B Uncensored | 44/56 | 82,86 → 78,73 | **5,0%** | 196,3 → 212,5 |
| GLM-5.3 Flash | 47/56 | 319,46 → 306,20 | **4,2%** | 44,0 → 45,9 |
| DeepSeek V4.1 Flash | 44/56 | 211,77 → 196,60 | **7,2%** | 56,9 → 61,3 |

Обе сборки дали одинаковые ответы в **448/448** сравнениях, включая ошибки. Каждая модель сравнивается со своей исходной сборкой.
<!-- /draft-summary -->

<a href="experiments/engine-pairs/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/draft-time-small-ru-va628512424fc.svg">
  <img src="assets/draft-time-ru-va516626d5507.svg" alt="Время на верных ответах и вызовах инструментов Muse для двух сборок." width="100%">
</picture>
</a>

</details>

<details>
<summary>Замеры отдельных изменений</summary>

<!-- cursor-runs -->
Отдельное сравнение [прогноза правок по последним токенам](experiments/edit-cursor/README.ru.md) с предыдущей сборкой на 56 запросах. Время на 12 правках измерено отдельно.
[Qwen4 35B A3B](experiments/edit-cursor/results/a3b.json) · [Qwen3.8 Flash Next Q2](experiments/edit-cursor/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/edit-cursor/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/edit-cursor/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/edit-cursor/results/muse.json) · [GLM-5.3 Flash](experiments/edit-cursor/results/glm.json) · [Qwen3.8 27B](experiments/edit-cursor/results/dense.json)
<!-- /cursor-runs -->

<!-- edit-results -->
**DeepSeek V4.1 Flash** · Время на 12 правок **108,14 → 84,61 с** (−21,76%). Время на 63 смешанных запросах изменилось на −1,48%. Все 85 ответов совпали. Прошли проверку 69/85.
<!-- /edit-results -->

<!-- fields-transfer -->
**DeepSeek V4.1 Flash** · 12 преобразований в новых форматах заняли **69,31 → 60,54 с** (−12,66%). На 63 смешанных запросах время изменилось на −1,41%. Из 107 ответов совпали все, проверки прошли 85/107.

**GLM-5.3 Flash** · 12 преобразований в новых форматах заняли **115,92 → 104,20 с** (−10,11%). На 63 смешанных запросах время изменилось на −0,02%. Из 107 ответов совпали все, проверки прошли 90/107.
<!-- /fields-transfer -->

<!-- sampling-summary -->
**[Семплирование Qwen](experiments/sampled-rows/README.ru.md)** · Время на 52 парах с одинаковыми ответами. Качество проверили отдельно на 196 парах с обычным случайным стартом.

- Qwen4 35B A3B · **79,80 → 71,84 с** (-9,98%) · верно 155 → 156 из 196.
<!-- /sampling-summary -->

<!-- read-ahead -->
**[До и после настройки на двух станциях](experiments/read-ahead/README.ru.md)** · Сравнили шаг чтения весов, длину черновика и распределение работы на GPU. В отчёте отдельно показаны короткие и длинные ответы, новые задачи и совпадения результатов.

[Запуски · 376](experiments/read-ahead/runs.json) · [Ответы · 4996](experiments/read-ahead/summary.json) · [Патчи и команды](experiments/read-ahead/METHOD.md)
<!-- /read-ahead -->

</details>

## Обработка запроса

[Разбиение входа GLM 5.3](experiments/prompt-partition/README.ru.md) влияет на время до первого токена. При возврате к длинному диалогу часть работы может сохранить [кэш в памяти](experiments/dialogue/README.ru.md#возврат-к-ветке-с-1-гиб). У DeepSeek меняется лимит кэша. У Muse [дополнительный патч C++](experiments/dialogue/early-fork.patch) также убирает лишний проход после ранней правки. Отдельный замер патча при равном кэше приведён в отчёте о диалогах. Этот режим не входит в сравнение 448 пар.

## Запуск

Загрузчики распределяют чтение между двумя SSD. Таймер останавливается, когда API готов принять запрос. Экономия при запуске учитывается отдельно от скорости генерации.

[Чтение весов Qwen](experiments/fast-start/README.ru.md) · [Загрузка Qwen на двух узлах](experiments/paired-rows/README.ru.md) · [Загрузка DeepSeek](experiments/paired-load/README.ru.md) · [Загрузка GLM](experiments/striped-load/README.ru.md)

<details>
<summary>Холодный запуск по моделям</summary>

<!-- qrows-ready -->
До готовности API в среднем **24,99 → 12,10 с** (−51,6%) за 8 пар запусков. Суммарное чтение с дисков **76,07 → 46,34 ГБ**. Все 93 ответа совпали. Проверки прошли 69. После загрузки 56 основных запросов заняли **129,28 → 128,92 с**. Скорость генерации **154,34 → 154,62 ток/с**.
<!-- /qrows-ready -->

<!-- stripe-ready -->
До готовности API в среднем **67,46 → 47,05 с** (−30,3%) за 8 пар запусков. Суммарное чтение с дисков **174,66 → 88,99 ГБ**. Все 93 ответа совпали. Проверки прошли 72. После загрузки 56 основных запросов заняли **330,39 → 332,46 с**. Скорость генерации **46,86 → 46,61 ток/с**.
<!-- /stripe-ready -->

<!-- launch-ready -->
Среднее время до готовности API **61,52 → 43,71 с** (сокращение на 29,0%). Станция с более быстрым SSD передаёт второй 35,84 ГБ. Ускорение в 7 из 8 пар запусков. По 93 запросам ответы совпали, проверку прошли 75.
<!-- /launch-ready -->

</details>

## Как повторить

После [сборки инструментов](docs/BUILD.md#build-the-local-tools) из корня проекта можно проверить локальные патчи и сверить диаграммы и ссылки с опубликованными данными. Для этих команд GPU не нужен.

~~~bash
native/build/prepare --profile glm-pair --check
native/build/pages --check
~~~

[Сопоставить две сборки](experiments/verified-drafts/README.ru.md#сравнение-двух-сборок) · [Пересчитать результаты](experiments/verified-drafts/README.ru.md#пересчёт-опубликованных-результатов) · [Генератор графиков C++](native/src/scoreboard.cpp) · [Данные всех профилей](experiments/engine-pairs/results/)
