![Strix Halo TP. Два компьютера MS-S1 MAX генерируют один ответ.](assets/strix-halo-ru-vacf6053addc1.svg)

<div align="center">

**[English](README.md) · [Модели](MODELS.ru.md) · [Сборка](docs/BUILD.md) · [Запуск](docs/RUN.md) · [Эксперименты](LAB.ru.md)**

</div>

Две **MS-S1 MAX по 128 ГБ** вместе генерируют один ответ. Движок распределяет вычисления между двумя Radeon 8060S. Станции обмениваются данными по прямым соединениям USB4.

**[Новые замеры C++/HIP](experiments/read-ahead/README.ru.md)** · Как чтение весов и длина черновика влияют на скорость двух станций. Отдельно показаны длинные ответы и проверка на новых задачах.

## Модели

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-ru-v83b4fdf4ed14.svg">
    <img alt="Медианная скорость восьми моделей, включая DeepSeek V4.1 Flash с окном 1М." src="assets/throughput-ru-vda6100b58ddb.svg">
  </picture>
</a>

**Пара** показывает медиану скорости API в ток/с, когда две станции генерируют один ответ. **Прирост** считаем к одной станции на тех же запросах. Прочерк означает, что сопоставимого замера нет. По названию модели откроются настройки и замеры.

<!-- models -->
| Модель · окно | Одна | Пара | Прирост | Код |
| :-- | --: | --: | --: | :-- |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | 101,32 | **121,67** | +20,09% | [RX4](engines/gufo/rx4.patch) |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | 104,66 | **120,29** | +14,94% | [Gufo](engines/gufo/engine.patch) |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | 65,87 | **90,06** | +36,72% | [RX4](engines/gufo/rx4.patch) |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | 56,83 | **74,62** | +31,30% | [RX4](engines/gufo/rx4.patch) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | — | **42,95** | — | [DSpark](experiments/deepseek-overlap/) |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | 31,33 | **39,32** | +25,48% | [Muse](engines/muse/engine.patch) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | 20,34 | **35,02** | +72,20% | [Laguna](engines/laguna/engine.patch) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | 26,14 | **32,91** | +25,89% | [Gufo](engines/gufo/engine.patch) |
<!-- /models -->

[Одна и две станции](RESULTS.md) · [8 моделей через API на C++](experiments/serving/README.ru.md) · [Длинные ответы Qwen4](experiments/gufo-cover/long/README.ru.md) · [Архив 397B и MiniMax](ARCHIVE.md)

## Что даёт настройка C++/HIP

На графике обе станции генерируют один ответ из 320 токенов. Здесь сравниваем скорость на стенде по суммарному времени генерации. В таблице моделей выше — медианы рабочего API.

<a href="experiments/read-ahead/README.ru.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/read-ahead-small-ru-v0eed9018241c.svg">
    <img alt="Сравнение двух профилей движка на двух станциях." src="assets/read-ahead-ru-v45596822d3e8.svg">
  </picture>
</a>

<!-- read-ahead -->
**Qwen4 35B Uncensored** · **+7,62%** на коротких ответах. Для **Qwen4 A3B** получили **+3,26%**. После загрузки и прогрева модели на [12 других задачах](experiments/read-ahead/README.ru.md#проверка-на-других-задачах) прирост составил **+1,89%** и **+1,15%** соответственно. Когда первый проход шёл после длинной серии, у A3B вышло **−0,42%**.

<details>
<summary>Что дали отдельные изменения в движках</summary>

**Qwen4 Uncensored** · при той же сборке и шаге чтения переход с фиксированного [лимита на переменный](experiments/read-ahead/README.ru.md#как-меняется-лимит-у-uncensored) дал **+2,82%**.

**Flash Next Q2** прибавила **+1,73%** с лимитом 6 МиБ. На одной сборке [смена шага чтения](experiments/read-ahead/payload/#change-the-stride) дала **+0,70%**.

**Flash Next Q4** прибавила **+2,87%** к исходному профилю. [Повторный тест](experiments/read-ahead/price/#combining-both-changes-on-flash-next-q4) дал **+2,37%**. При одинаковом чтении весов [выбор длины черновика](experiments/read-ahead/price/#both-orders-on-flash-next-q4) дал **+0,94%**. На Q2 и обеих Qwen4 он замедлял генерацию.

**Qwen3.8 27B** · `both-full` · **+1,53%**. В одной сборке [подбор сетки для двух типов матриц](experiments/read-ahead/sliced/#both-orders) дал **+0,33%**.

**GLM-5.3 Flash** · `read8` · **+0,88%**. В одной сборке [настройка чтения весов](experiments/read-ahead/laguna/) дала **+0,41%**.

</details>

[Все серии](experiments/read-ahead/README.ru.md) · 224 запуска, 2512 ответов · [Патчи и запуск](experiments/read-ahead/METHOD.md) · [Данные](experiments/read-ahead/summary.json)
<!-- /read-ahead -->

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-ru-v84e585994e61.svg">
    <img alt="Скорость DeepSeek с окном 1М на коде и текстах, отдельный замер загрузчика C++." src="assets/deepseek-1214-ru-v8590f0e89779.svg">
  </picture>
</a>

<!-- deepseek -->
[Рабочий API](models/deepseek-v41-flash/deployed.json) · **42,95 ток/с** по медиане 20 ответов. Окно 1М, температура 0, рассуждение выключено. Первый токен за 249 мс по медиане.

По общему времени генерации код дал **60,79** ток/с, обычный текст **39,38**, весь набор **45,84**. Порог 50 ток/с достигнут в 8 из 8 ответов с кодом и 0 из 12 текстовых ответов.
<!-- /deepseek -->

[Патчи и замеры](experiments/deepseek-overlap/README.ru.md) · [Параметры чата и первый токен](experiments/deepseek-overlap/SAMPLING.ru.md) · [Длинные ответы](experiments/deepseek-projections/README.ru.md) · [Роутеры](experiments/stream-languages/#router-pair)

В отдельном тесте модель [вернула три записи в нужном порядке](models/deepseek-v41-flash/retrieval.json) из 1 045 271 входного токена. Первый токен появился через **15 мин 39 с**. В [восьми задачах на исправление JavaScript](experiments/repair/) режимы Off и Low решили по **7 из 8**. Max при лимите 8192 токена решил **5 из 8**.

[Исходный замер при 1М](models/deepseek-v41-flash/speed-1m.json) · [Загрузчик на C++](experiments/deepseek-load/) · [Роутер на C++](native/router/) · [Уровни рассуждения](experiments/effort/)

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
