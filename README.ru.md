![Strix Halo TP. Два компьютера MS-S1 MAX генерируют один ответ.](assets/strix-halo-ru-vacf6053addc1.svg)

<div align="center">

**[English](README.md) · [Модели](MODELS.ru.md) · [Сборка](docs/BUILD.md) · [Запуск](docs/RUN.md) · [Эксперименты](LAB.ru.md)**

</div>

Две **MS-S1 MAX по 128 ГБ** вместе генерируют один ответ. Движок распределяет вычисления между двумя Radeon 8060S. Станции обмениваются данными по прямым соединениям USB4.

<!-- verified-preparation -->
**[Применить все патчи по имени модели](experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков)** · `native/build/prepare --profile glm-pair --out work/glm`
<!-- /verified-preparation -->

<details>
<summary>Исходный код и патчи C++ для каждой модели</summary>

**Патчи C++** · [Прогноз правок](experiments/edit-cursor/README.ru.md) · [Семплирование Qwen](experiments/sampled-rows/README.ru.md) · [Повторяющиеся правки](experiments/repeated-edits/README.ru.md) · [Прогноз полей](experiments/field-transfer/README.ru.md) · [Загрузка Flash Q2](experiments/paired-rows/rows.patch) · [Qwen4 / Flash Q2](experiments/verified-drafts/qwen.patch) · [Flash Q4](experiments/verified-drafts/flash-q4.patch) · [Qwen3.8 27B](experiments/verified-drafts/dense.patch) · [Muse](experiments/verified-drafts/muse.patch) · [DeepSeek TP](experiments/deepseek-overlap/combined/) · [DeepSeek A](experiments/verified-drafts/deepseek.patch) · [DeepSeek B](experiments/block-schedule/span.patch) · [Старт DeepSeek](experiments/paired-load/relay.patch) · [Q6_K](experiments/glm-q6/) · [GLM 5.3 A](experiments/verified-drafts/glm.patch) · [GLM 5.3 B](experiments/prompt-partition/interval.patch) · [Старт GLM 5.3](experiments/striped-load/stripes.patch) · [GLM 5.4](engines/llama-glm/engine.patch) · [Как применить](experiments/verified-drafts/README.ru.md#как-повторить)

</details>

## Модели

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-ru-vd449e7ac477e.svg">
    <img alt="Скорость в ток/с. Медиана API для восьми активных профилей и одного архивного результата. Для каждого активного профиля сравнили две сборки, каждая выполнила 28 заданий дважды." src="assets/throughput-ru-ve110b066cbfb.svg">
  </picture>
</a>

<!-- current-api -->
**[Повторный тест API](experiments/verified-drafts/api/) на установленных сборках** — Qwen4 35B Uncensored, Qwen4 35B A3B, Qwen3.8 Flash Next Q2, Qwen3.8 Flash Next Q4, Muse Glimmer 1.5 30B, DeepSeek V4.1 Flash, GLM-5.3 Flash, Qwen3.8 27B.
<!-- /current-api -->

<!-- sampling-summary -->
**[Семплирование Qwen](experiments/sampled-rows/README.ru.md)** · Время на 52 парах с одинаковыми ответами. Качество проверили отдельно на 196 парах с обычным случайным стартом.

- Qwen4 35B A3B · **79,80 → 71,84 с** (-9,98%) · верно 155 → 156 из 196.
<!-- /sampling-summary -->

Для [экспериментальной GLM-5.4](models/glm54-pair/) в таблице приведён архивный замер. См. [проверку повторов текста и вызовов инструментов](experiments/decoding-loops/README.ru.md).

**Медиана API** сравнивает одну и две станции на одинаковых заданиях с ответами по 320 токенов. **Прирост** показывает разницу с одной станцией.

**[56 запросов](experiments/engine-pairs/README.ru.md)** — 28 заданий в двух порядках, всего 42 разных входа. Сравнили сборку до проверки черновиков и установленную версию со всеми принятыми патчами этой серии. Обе работали на тех же двух GPU. Скорость равна числу сгенерированных токенов, делённому на суммарное время генерации. Включены ошибки. Шкалы у колонок разные. Прочерк означает, что парного замера нет.

<!-- models -->
| Модель · окно | Одна | Пара | Прирост | Код | 56 запросов · до → после |
| :-- | --: | --: | --: | :-- | --: |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | 104,66 | **128,16** | +22,46% | [Gufo](engines/gufo/engine.patch) · [size3](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) | 208,83 → **225,11** |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | 101,32 | **123,84** | +22,22% | [RX4](engines/gufo/rx4.patch) · [line8](models/qwen4-35b-a3b/#matched-engine-tests) | 201,77 → **225,40** |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | 65,87 | **93,04** | +41,26% | [RX4](engines/gufo/rx4.patch) · [line6](models/qwen38-flash-next-q2/#matched-engine-tests) | 139,08 → **153,41** |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | 56,83 | **76,98** | +35,45% | [RX4](engines/gufo/rx4.patch) · [width-fixed](models/qwen38-flash-next-q4/#matched-engine-tests) | 118,19 → **132,55** |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | 31,33 | **43,81** | +39,83% | [Muse](engines/muse/engine.patch) · [stride-draft](models/muse-glimmer-15-30b/#matched-engine-tests) | 42,33 → **88,04** |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | — | **42,68** | — | [DSpark](experiments/deepseek-overlap/) | 57,22 → **61,55** |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | 20,34 | **35,64** | +75,26% | [Laguna](engines/laguna/engine.patch) · [read8](models/glm53-flash/#matched-engine-tests) | 44,68 → **47,25** |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | 26,14 | **33,86** | +29,52% | [Gufo](engines/gufo/engine.patch) · [both-full](models/qwen38-27b/#matched-engine-tests) | 53,31 → **56,78** |
| [GLM-5.4](models/glm54-pair/) · 32K | — | **10,31** | — | [llama.cpp](engines/llama-glm/engine.patch) | — |
<!-- /models -->

<details>
<summary>Замеры отдельных изменений движка и загрузки</summary>

Время запуска и повторные замеры ответов приведены отдельно для [Flash Q2](experiments/paired-rows/README.ru.md) и [Flash Q4](experiments/fast-start/README.ru.md).

У **DeepSeek** в [предыдущем сравнении на 56 задачах](experiments/repeated-edits/results/deepseek.json) к версии с [прогнозом полей](experiments/field-transfer/results/deepseek.json) добавили [прогноз правок](experiments/repeated-edits/README.ru.md). Сохранили предыдущие сравнения [черновиков](experiments/verified-drafts/results/deepseek.json) и [порядка обмена](experiments/block-schedule/results/deepseek.json). Для колонки API проведена [новая серия из 72 запросов](experiments/verified-drafts/api/deepseek-v41-flash.json) со [совместным чтением весов](experiments/paired-load/README.ru.md), [прогнозом полей](experiments/field-transfer/README.ru.md) и [прогнозом правок](experiments/repeated-edits/README.ru.md).

В [отдельной серии для GLM‑5.3](experiments/field-transfer/results/glm.json) измерили эффект прогноза полей на той же паре GPU.

<!-- cursor-runs -->
Отдельное сравнение [прогноза правок по последним токенам](experiments/edit-cursor/README.ru.md) с предыдущей сборкой на 56 запросах. Время на 12 правках измерено отдельно.
[Qwen4 35B A3B](experiments/edit-cursor/results/a3b.json) · [Qwen3.8 Flash Next Q2](experiments/edit-cursor/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/edit-cursor/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/edit-cursor/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/edit-cursor/results/muse.json) · [GLM-5.3 Flash](experiments/edit-cursor/results/glm.json) · [Qwen3.8 27B](experiments/edit-cursor/results/dense.json)
<!-- /cursor-runs -->

</details>

[Повторить замер для графика на C++](experiments/verified-drafts/api/#repeat-the-chart-test) · `native/build/bench --model glm-pair --family glm --port 8080 --suite api --out glm-api.jsonl`

[**`compare-runs`** · Сравнить две сборки](experiments/verified-drafts/README.ru.md#сравнение-двух-сборок) · [Построить SVG по опубликованным данным на CPU](experiments/verified-drafts/README.ru.md#пересчёт-опубликованных-результатов)

[Одна и две станции](RESULTS.md) · [Первый замер API на C++](experiments/serving/README.ru.md) · [Длинные ответы Qwen4](experiments/gufo-cover/long/README.ru.md) · [Архив 397B и MiniMax](ARCHIVE.md)

## Семплирование Qwen на двух GPU

Фиксируем начальное состояние генератора для каждой пары. Две сборки дают одинаковые ответы. Время включает обработку запроса и все ошибки. Обычная случайная генерация проверена отдельно.

<a href="experiments/sampled-rows/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/sampling-time-small-ru-v389e56f68c4c.svg">
  <img alt="Qwen на двух GPU. Время и скорость генерации в разных режимах семплирования." src="assets/sampling-time-ru-v3e21b223c8bf.svg" width="100%">
</picture>
</a>

[**Патчи C++, режимы и проверка качества**](experiments/sampled-rows/README.ru.md)

## Прогноз повторяющихся правок

Для каждой модели сравниваем две сборки на одних и тех же входных данных. Когда в ответе повторяется одна замена, движок предлагает её следующие вхождения. Основная модель проверяет каждый предложенный токен. На графике указано суммарное время ответа, включая чтение входа и ошибки. Скорость свободной генерации измеряется отдельно.

<picture>
  <source media="(max-width: 600px)" srcset="assets/cursor-time-small-ru-vde26f23f4cff.svg">
  <img alt="Время на 12 повторяющихся правок до и после изменения движка. Приведены результаты на 63 обычных запросах." src="assets/cursor-time-ru-v36a3988f61bd.svg" width="100%">
</picture>

[Сравнение моделей, данные и исходники C++](experiments/edit-cursor/README.ru.md)

## Повторяющиеся правки в DeepSeek

<!-- edit-results -->
**DeepSeek V4.1 Flash** · Время на 12 правок **108,14 → 84,61 с** (−21,76%). Время на 63 смешанных запросах изменилось на −1,48%. Все 85 ответов совпали. Прошли проверку 69/85.
<!-- /edit-results -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/edit-time-small-ru-v8b7e0bc4fb86.svg">
  <img alt="Время на шесть видов правок. Обе версии на одной шкале, в каждой строке два запроса." src="assets/edit-time-ru-vbff92b2349d2.svg" width="100%">
</picture>

[Парные замеры и команды](experiments/repeated-edits/README.ru.md) · [C++](experiments/repeated-edits/rewrite.hpp) · [Патч](experiments/repeated-edits/deepseek.patch)

## Прогноз полей с проверкой

<!-- fields-transfer -->
**DeepSeek V4.1 Flash** · 12 преобразований в новых форматах заняли **69,31 → 60,54 с** (−12,66%). На 63 смешанных запросах время изменилось на −1,41%. Из 107 ответов совпали все, проверки прошли 85/107.

**GLM-5.3 Flash** · 12 преобразований в новых форматах заняли **115,92 → 104,20 с** (−10,11%). На 63 смешанных запросах время изменилось на −0,02%. Из 107 ответов совпали все, проверки прошли 90/107.
<!-- /fields-transfer -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/field-time-small-ru-vf26f08f4820b.svg">
  <img alt="Время до конца ответа. Исходные и новые форматы, контрольные запросы и смешанная серия." src="assets/field-time-ru-v3593b6777d75.svg" width="100%">
</picture>

[Замеры, код и повтор теста](experiments/field-transfer/README.ru.md) · [C++](experiments/field-transfer/field_tokens.hpp)

## Проверка черновика на двух GPU

<!-- engine-references -->
**[Время ответа, порядок запусков и интервалы 95%](experiments/engine-pairs/README.ru.md)**

[Qwen4 35B A3B](experiments/engine-pairs/results/a3b.json) · [Qwen4 35B Uncensored](experiments/engine-pairs/results/uncensored.json) · [Qwen3.8 Flash Next Q2](experiments/engine-pairs/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/engine-pairs/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/engine-pairs/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/engine-pairs/results/muse.json) · [GLM-5.3 Flash](experiments/engine-pairs/results/glm.json) · [Qwen3.8 27B](experiments/engine-pairs/results/dense.json)
<!-- /engine-references -->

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

[63 дополнительные проверки на длинных входах, рассуждении и семплировании](experiments/verified-drafts/README.ru.md#дополнительные-проверки-на-длинных-ответах-и-входах)

<a href="experiments/engine-pairs/README.ru.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/draft-time-small-ru-va628512424fc.svg">
    <img alt="Время вызовов инструментов на Muse и средняя длительность успешного запроса каждой модели до и после патчей C++." src="assets/draft-time-ru-va516626d5507.svg">
  </picture>
</a>

**[Патчи C++, замеры и повторение теста](experiments/verified-drafts/README.ru.md)**

**[Исходные замеры C++/HIP](experiments/read-ahead/README.ru.md)** · Как чтение весов и длина черновика влияют на скорость двух станций. Отдельно показаны длинные ответы и проверка на новых задачах.

## GLM-5.4 · Запуск на двух GPU

[Проверка повторов и вызовов GLM на C++](experiments/decoding-loops/README.ru.md)

<!-- glm-api-result -->
**GLM-5.4 · LoopAware IQ2**. Оба запуска прошли на одной паре GPU с одинаковыми весами. Медиана по 20 ответам длиной 320 токенов — **7,55 → 10,31 ток/с** после первого токена и **7,09 → 9,50 ток/с** с учётом чтения запроса.

**Новый код** · Медиана по восьми ответам после первого токена составила 7,55 → **12,69 ток/с**.

**Повторяющаяся правка C++** · 7,23 → **57,34 ток/с** после первого токена. Модель подтвердила 1015 из 1047 токенов ответа по исходнику. Весь запрос занял 31,06 с. [Патч C++](experiments/verified-edits/sampled.patch) · [Все правки](experiments/verified-edits/README.ru.md)

Задачи с эталоном · **76/91 → 75/91**. Число исправленных ошибок — 1, новых — 2. Профиль экспериментальный. [Сравнение API](experiments/paired-upload/README.ru.md) · [Код, диалоги и история](experiments/decoding-loops/README.ru.md)
<!-- /glm-api-result -->

<!-- glm-starts -->
Медиана времени до готовности API для нового процесса, четыре запуска на режим. **Compact IQ1M** 180,00 → 110,30 с (−38,7%). **LoopAware IQ2** 218,00 → 133,60 с (−38,7%). Совпали все 24 пары ответов. Скорость генерации измерялась отдельно.
<!-- /glm-starts -->

<a href="experiments/paired-upload/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-start-small-ru-v22b7c4a8d579.svg">
  <img alt="Время до готовности GLM-5.4 в двух режимах загрузки" src="assets/glm-start-ru-vb063e89283dd.svg" width="100%">
</picture>
</a>

[**Повторить сравнение**](experiments/paired-upload/README.ru.md) · [C++](experiments/paired-upload/loading.patch) · [JSON](experiments/paired-upload/starts.json)

### Обработка длинного запроса

<a href="experiments/expert-tiles/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-input-small-ru-v7a4599e08ca9.svg">
  <img alt="Время обработки одного запроса из 7 375 токенов" src="assets/glm-input-ru-v41e833008807.svg" width="100%">
</picture>
</a>

[**Повторить замер ввода**](experiments/expert-tiles/README.ru.md) · [C++](experiments/expert-tiles/route_tiles.hpp) · [JSON](experiments/expert-tiles/prefill.json)

### Повторяющиеся правки кода

В обоих ответах модель повторяет одну и ту же замену по всему модулю. Скорость свободной генерации показана на главном графике.

<a href="experiments/verified-edits/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-edits-small-ru-vfaad5ec7f2a2.svg">
  <img alt="Проверяемые правки кода на GLM-5.4. Две скорости выдачи и полное время шести задач" src="assets/glm-edits-ru-vf85a1c01b415.svg" width="100%">
</picture>
</a>

[**Повторить проверку правок**](experiments/verified-edits/README.ru.md) · [C++](experiments/verified-edits/sampled.patch) · [JSON](experiments/verified-edits/edits.json)

### Генерация структурированных записей

На каждом новом списке модель пишет начало ответа. Алгоритм на C++ определяет, как связаны поля, и предлагает следующие строки. GLM проверяет предложения. Здесь в расчёт входит время чтения запроса. Для свободной генерации смотрите главный график.

<!-- fields-intro -->
На 12 преобразованиях медиана скорости выдачи составила **15,51 → 52,49 ток/с**. С учётом чтения запроса **13,95 → 38,75 ток/с**. Пройдено 12/12 проверок.
<!-- /fields-intro -->

<a href="experiments/record-drafts/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-fields-small-ru-v6e2fd5c4ce9a.svg">
  <img alt="Полная скорость шести преобразований на GLM-5.4 IQ2" src="assets/glm-fields-ru-v2e95be1a707f.svg" width="100%">
</picture>
</a>

[**Повторить обе серии**](experiments/record-drafts/README.ru.md) · [C++](experiments/record-drafts/fields.patch) · [JSON](experiments/record-drafts/times.json)

## GLM · как модель справляется с инструментами

<!-- glm-checks -->
**GLM-5.3 Flash** прошла 15/21 в диалогах, 12/12 с историей, 5/6 на коде. Повторы отмечены в 0 из 39 проверок.
<!-- /glm-checks -->

В каждом столбце одна задача. В одном ответе могут сочетаться несколько признаков. В таблице по ссылке отдельно показаны повторы вызовов, текста и рассуждений.

<a href="experiments/decoding-loops/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-outcomes-small-ru-v2eef0597408f.svg">
  <img alt="GLM. Успех, повторы, пустой ответ на лимите и некорректные вызовы для каждой задачи." src="assets/glm-outcomes-ru-v3314f86b89bd.svg" width="100%">
</picture>
</a>

[**Задачи, результаты и запуск на C++**](experiments/decoding-loops/README.ru.md)

## Qwen · совместная загрузка с двух SSD

<picture>
  <source media="(max-width: 600px)" srcset="assets/qwen-start-small-ru-v28b614ff301e.svg">
  <img alt="Среднее время до готовности API и объём чтения с дисков на двух станциях." src="assets/qwen-start-ru-v9daf49e35e30.svg" width="100%">
</picture>

[Патчи C++, парные замеры и команды](experiments/paired-rows/mixed.ru.md)

<details>
<summary>Flash Q2 · восемь пар запусков</summary>

<!-- qrows-ready -->
До готовности API в среднем **24,99 → 12,10 с** (−51,6%) за 8 пар запусков. Суммарное чтение с дисков **76,07 → 46,34 ГБ**. Все 93 ответа совпали. Проверки прошли 69. После загрузки 56 основных запросов заняли **129,28 → 128,92 с**. Скорость генерации **154,34 → 154,62 ток/с**.
<!-- /qrows-ready -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/qwen-load-small-ru-vf2fe86f0775f.svg">
  <img alt="Время до готовности Qwen3.8 Flash Q2. Восемь пар запусков." src="assets/qwen-load-ru-va42975a70df6.svg" width="100%">
</picture>

[Все запуски, три доли и проверка на длинном вводе](experiments/paired-rows/README.ru.md) · [C++](experiments/paired-rows/rows.patch)

</details>

## GLM-5.3 Flash · одно чтение больших тензоров

<!-- stripe-ready -->
До готовности API в среднем **67,46 → 47,05 с** (−30,3%) за 8 пар запусков. Суммарное чтение с дисков **174,66 → 88,99 ГБ**. Все 93 ответа совпали. Проверки прошли 72. После загрузки 56 основных запросов заняли **330,39 → 332,46 с**. Скорость генерации **46,86 → 46,61 ток/с**.
<!-- /stripe-ready -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-load-small-ru-vad38a26eb8c1.svg">
  <img alt="Время до готовности GLM-5.3 в секундах для каждой из восьми пар запусков. Чем короче полоса, тем быстрее запуск." src="assets/glm-load-ru-v48156103fec9.svg" width="100%">
</picture>

[Сборка обеих версий и проверка передачи](experiments/striped-load/README.ru.md) · [C++](experiments/striped-load/stripes.patch) · [JSON](experiments/striped-load/starts.json)

## GLM-5.3 Flash · деление последнего блока запроса

На последнем неполном блоке каждая GPU вычисляет свою часть строк. Веса и алгоритм проверки черновика сохранены. В [предыдущем сравнении на 56 задачах](experiments/verified-drafts/results/glm.json) измеряли эффект проверки черновиков. Главный график учитывает также последующие патчи. В столбце API показаны [72 запроса после включения прогноза полей](experiments/verified-drafts/api/glm53-flash.json). [Сравнение загрузчиков](experiments/field-transfer/previous/glm53-flash.json). Влияние деления блока измерено [отдельно](experiments/striped-load/previous/glm53-flash.json).

На коротких запросах скорость API почти не изменилась, 35,65 → 35,63 ток/с. Все 72 ответа совпали, включая ошибки. Время удалось сэкономить при обработке длинного ввода.

<a href="experiments/prompt-partition/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/prompt-time-small-ru-v694cb0dfc666.svg">
  <img alt="Обработка входа, время до первого события потока и полное время до и после изменения движка." src="assets/prompt-time-ru-vbff5b0d42a0c.svg">
</picture>
</a>

**[Код C++, время и проверка ответов](experiments/prompt-partition/README.ru.md)**

## Загрузка своей части весов на каждой станции

Обе станции хранят исходные файлы. При загрузке крупных матриц экспертов каждая станция читает свою часть строки с выравниванием по 4 КиБ.

**Qwen4 35B A3B** · В четырёх парах запусков среднее время загрузки весов снизилось с 12,3 до 9,7 с. API стал доступен за 11,8 с вместо 14,4 с. Все 60 ответов совпали, 48 прошли проверку.

**Qwen4 35B Uncensored** · В четырёх парах запусков среднее время загрузки весов снизилось с 12,4 до 9,7 с. API стал доступен за 12,1 с вместо 14,4 с. Все 60 ответов совпали, 48 прошли проверку.

Flash Q4 загрузилась быстрее в 3 из 4 пар. Замедление тоже включено в среднее.

<a href="experiments/fast-start/README.ru.md">
  <picture>
      <source media="(max-width: 600px)" srcset="assets/load-time-small-ru-vb5f9d8610d8e.svg">
      <img alt="Среднее время загрузки модели и объём чтения двух процессов до и после разделения работы." src="assets/load-time-ru-v871388c9926f.svg">
  </picture>
</a>

**[Замеры каждого запуска, побайтовая сверка и сборка](experiments/fast-start/README.ru.md)**

## Смена ветки диалога

Сервер уже помнит текущий диалог. Дополнительные снимки в памяти позволяют быстро вернуться к прежней ветке. У двух Qwen4 медиана ожидания при смене ветки сократилась примерно с 2,8 до 0,12 с. Обычное продолжение заняло на 14–15 мс больше. Скорость генерации показана отдельно на основном графике.

<picture>
    <source media="(max-width: 600px)" srcset="assets/dialogue-time-small-ru-v8efd04c9937a.svg">
    <img alt="Медиана времени до первого текста для 9 прямых продолжений и 5 смен ветки с дополнительными снимками и без них." src="assets/dialogue-time-ru-v84ddfde79507.svg">
</picture>

[Все запросы, исправления, расход памяти и методика](experiments/dialogue/README.ru.md)

## Время ответа

Скорости и прирост взяты из тех же запросов, что в [таблице моделей](#модели). Для двух станций добавили медианное время до первого и до 320-го токена.

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/api-latency-small-ru-vc0e65de4bfc9.svg">
    <img alt="Скорость API, прирост к одной станции и время ответа на двух станциях для восьми активных профилей и одного архивного результата." src="assets/api-latency-ru-v7701bd89308f.svg">
  </picture>
</a>

## Что даёт настройка C++/HIP

<!-- read-ahead -->
**[До и после настройки на двух станциях](experiments/read-ahead/README.ru.md)** · Сравнили шаг чтения весов, длину черновика и распределение работы на GPU. В отчёте отдельно показаны короткие и длинные ответы, новые задачи и совпадения результатов.

[Запуски · 376](experiments/read-ahead/runs.json) · [Ответы · 4996](experiments/read-ahead/summary.json) · [Патчи и команды](experiments/read-ahead/METHOD.md)
<!-- /read-ahead -->

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-ru-v5bee11428a7a.svg">
    <img alt="Скорость DeepSeek с окном 1М на коде и текстах, отдельный замер загрузчика C++." src="assets/deepseek-1214-ru-vf326227bb721.svg">
  </picture>
</a>

<!-- deepseek -->
[Рабочий API](experiments/verified-drafts/api/deepseek-v41-flash.json) · **42,68 ток/с** по медиане 20 ответов. Окно 1М, температура 0, рассуждение выключено. Первый токен за 250 мс по медиане.

По общему времени генерации код дал **61,97** ток/с, обычный текст **39,18**, весь набор **45,94**. Порог 50 ток/с достигнут в 8 из 8 ответов с кодом и 0 из 12 текстовых ответов.
<!-- /deepseek -->

[Патчи и замеры](experiments/deepseek-overlap/README.ru.md) · [Параметры чата и первый токен](experiments/deepseek-overlap/SAMPLING.ru.md) · [Длинные ответы](experiments/deepseek-projections/README.ru.md) · [Роутеры](experiments/stream-languages/#router-pair)

В отдельном тесте модель [вернула три записи в нужном порядке](models/deepseek-v41-flash/retrieval.json) из 1 045 271 входного токена. Первый токен появился через **15 мин 39 с**. В [восьми задачах на исправление JavaScript](experiments/repair/) режимы Off и Low решили по **7 из 8**. Max при лимите 8192 токена решил **5 из 8**.

[Исходный замер при 1М](models/deepseek-v41-flash/speed-1m.json) · [Загрузчик на C++](experiments/deepseek-load/) · [Роутер на C++](native/router/) · [Уровни рассуждения](experiments/effort/)

## DeepSeek V4.1 Flash · чтение с двух SSD

<!-- launch-ready -->
Среднее время до готовности API **61,52 → 43,71 с** (сокращение на 29,0%). Станция с более быстрым SSD передаёт второй 35,84 ГБ. Ускорение в 7 из 8 пар запусков. По 93 запросам ответы совпали, проверку прошли 75.
<!-- /launch-ready -->

<a href="experiments/paired-load/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/expert-load-small-ru-v88621e6437f2.svg">
  <img alt="Время до готовности DeepSeek при локальном чтении и с передачей части весов. Оба порядка запуска." src="assets/expert-load-ru-ve6762ee8cad6.svg" width="100%">
</picture>
</a>

**[Сборка обеих версий и результаты запусков](experiments/paired-load/README.ru.md)** · [C++](experiments/paired-load/shared_rows.hpp) · [HIP](experiments/paired-load/relay.patch)

## DeepSeek V4.1 Flash · обмен во время вычислений

Два GPU начинают обмен результатом общего эксперта, пока ещё считаются выбранные эксперты. A — предыдущий профиль C++. В варианте B этот порядок действует при проверке блоков размером до 16 строк. Веса и модель черновика одинаковы.

<a href="experiments/block-schedule/README.ru.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/block-speed-small-ru-v073998b798ed.svg">
    <img alt="Скорость генерации DeepSeek с изменённой передачей данных на двух GPU. Оба порядка запуска и 95% интервал." src="assets/block-speed-ru-vba73ab965d10.svg">
  </picture>
</a>

[Патч C++](experiments/block-schedule/span.patch) · [Сравнение на 56 + 7 запросах](experiments/block-schedule/README.ru.md) · [52 проверки семплирования](experiments/block-schedule/sampling/deepseek.json)

<!-- history-gpu -->
## GLM 5.4 · объединение кэша на GPU

На втором проходе патч копирует только локальное окно и восстанавливает исходное содержимое кэша. При **8 192 строках Q8** операция ускорилась **в 2,47–4,16 раза**. При 256 строках быстрее исходный вариант. По этому графику нельзя предсказать скорость генерации всей модели.

<a href="experiments/loop-history/README.ru.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/loop-history-small-ru-v638712e45737.svg">
    <img alt="Ускорение объединения кэша Q8 на одном GPU для истории от 256 до 262144 строк." src="assets/loop-history-ru-v9cecdad2e800.svg">
  </picture>
</a>

[Патч C++](experiments/loop-history/window.patch) · [Тест без весов](experiments/loop-history/README.ru.md) · [Все 1 728 пар](experiments/loop-history/samples.json)
<!-- /history-gpu -->

## Как повторить замер

1. [Выберите модель](MODELS.ru.md) и [подготовьте веса](docs/WEIGHTS.md). Веса нужно скачать отдельно.
2. [Соберите движок](docs/BUILD.md) на обеих станциях и [соедините узлы](docs/RUN.md). Для профиля C++/HIP раскройте **Build and preview this profile** на странице модели. Там указаны порядок патчей и параметры запуска.
3. [Замерьте поток клиентом на C++](native/#time-the-stream) и [сравните результаты](RESULTS.md).

Проверка цифр не требует весов моделей. Установите [зависимости для C++20](docs/BUILD.md#linux-prerequisites) и выполните команды из корня репозитория.

```sh
b=native/build
cmake -S native -B "$b" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$b" -j4 \
  --target pages
"$b/pages" --check
```

## Как считали

В таблице указана медиана по 20 ответам длиной 320 токенов. У Muse было 10 ответов. [Запросы](bench/prompts.json) выполняли по одному при нулевой температуре с отключёнными рассуждениями. Время генерации отсчитывали от первого токена. Окно показывает доступную ёмкость. [Скорость с заполненным окном](RESULTS.md#long-context-and-quality) измеряли отдельно.

[Изменения в движках](MODELS.ru.md) · [Эксперименты](LAB.ru.md) · [Утилиты](native/) · [MIT](LICENSE) · [Сторонние лицензии](LICENSES/)
