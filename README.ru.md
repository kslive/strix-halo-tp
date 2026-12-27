![Strix Halo TP. Два компьютера MS-S1 MAX генерируют один ответ.](assets/strix-halo-ru-vacf6053addc1.svg)

<div align="center">

**[English](README.md) · [Модели](MODELS.ru.md) · [Сборка](docs/BUILD.md) · [Запуск](docs/RUN.md) · [Эксперименты](LAB.ru.md)**

</div>

Две **MS-S1 MAX по 128 ГБ** вместе генерируют один ответ. Движок распределяет вычисления между двумя Radeon 8060S. Станции обмениваются данными по прямым соединениям USB4.

## Модели

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-ru-v3c419b1b76d9.svg">
    <img alt="Медианная скорость восьми моделей, включая DeepSeek V4.1 Flash с окном 1М." src="assets/throughput-ru-ve91dfd8bec67.svg">
  </picture>
</a>

По названию модели откроются настройки и замеры. В столбце «Код» — изменения в движках.

<!-- models -->
| Модель · окно | ток/с | Код |
| :-- | --: | :-- |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | **121,67** | [RX4](engines/gufo/rx4.patch) |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | **120,29** | [Gufo](engines/gufo/engine.patch) |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | **90,06** | [RX4](engines/gufo/rx4.patch) |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | **74,62** | [RX4](engines/gufo/rx4.patch) |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | **39,32** | [Muse](engines/muse/engine.patch) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | **38,35** | [DSpark](experiments/deepseek-load/) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | **35,02** | [Laguna](engines/laguna/engine.patch) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | **32,91** | [Gufo](engines/gufo/engine.patch) |
<!-- /models -->

[Одна и две станции](RESULTS.md) · [8 моделей через API на C++](experiments/serving/README.ru.md) · [Длинные ответы Qwen4](experiments/gufo-cover/long/README.ru.md) · [Архив 397B и MiniMax](ARCHIVE.md)

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-ru-v616a3364e908.svg">
    <img alt="Скорость DeepSeek с окном 1М на коде и текстах, отдельный замер загрузчика C++." src="assets/deepseek-1214-ru-vf76d5659b39f.svg">
  </picture>
</a>

<!-- deepseek -->
При окне 1М медиана по 20 коротким ответам составила **38,35 ток/с**. По суммарному времени генерации получаем **58,11** на коде, **34,90** на текстах и **41,54 ток/с** на всём наборе. Медиана до первого токена составила 252 мс.

При [повторе через локальный API](experiments/stream-languages/#deepseek-full) на тех же заданиях получили **39,87 ток/с** (+3,97% к исходной медиане). С дополнительным разбором потока на C++ вышло **39,75 ток/с**. Все 20 пар ответов совпали.

[Сравнение роутеров](experiments/stream-languages/#router-pair) на одном запущенном движке дало **39,55 ток/с** через Rust и **39,41 ток/с** через C++. C++ выиграл 9 из 20 пар. Устойчивого ускорения генерации при смене роутера не обнаружили.
<!-- /deepseek -->

[Текущая проверка](experiments/deepseek-pair/README.ru.md) · **39,54 ток/с** на рабочем API. От 50 ток/с получили 7 из 8 ответов с кодом и 0 из 12 текстовых. [Длинные ответы и тесты ядер](experiments/deepseek-projections/README.ru.md).

В отдельном тесте модель [вернула три записи в нужном порядке](models/deepseek-v41-flash/retrieval.json) из 1 045 271 входного токена. Первый токен появился через **15 мин 39 с**. В [восьми задачах на исправление JavaScript](experiments/repair/) режимы Off и Low решили по **7 из 8**. Max при лимите 8192 токена решил **5 из 8**.

[Замеры при 1М](models/deepseek-v41-flash/speed-1m.json) · [Загрузчик на C++](experiments/deepseek-load/) · [Роутер на C++](native/router/) · [Уровни рассуждения](experiments/effort/)

## Как повторить замер

1. [Выберите модель](MODELS.ru.md) и [подготовьте веса](docs/WEIGHTS.md). Веса нужно скачать отдельно.
2. [Соберите движок](docs/BUILD.md) на обеих станциях и [запустите два процесса](docs/RUN.md).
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
