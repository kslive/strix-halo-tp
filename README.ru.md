![Strix Halo TP. Два компьютера MS-S1 MAX генерируют один ответ.](assets/strix-halo-ru-vacf6053addc1.svg)

<div align="center">

**[English](README.md) · [Запуск](docs/README.ru.md) · [Модели](MODELS.ru.md) · [C++ и HIP](PATCHES.ru.md) · [Замеры](RESULTS.ru.md) · [Опыты](LAB.ru.md)**

</div>

# Один ответ, два GPU

Две станции **MS-S1 MAX** по USB4 вместе генерируют один ответ. У каждой своя Radeon 8060S и [128 ГБ общей памяти](MODELS.ru.md#память-deepseek-на-двух-станциях). Для восьми конфигураций сравнили [одну станцию с парой](#модели) и отдельно измерили [эффект патчей C++ и HIP](#что-дали-патчи).

## Модели

<!-- station-speed -->
Наибольший прирост · **GLM-5.3 Flash** 20,34 → **35,64 ток/с** (+75,26%).
<!-- /station-speed -->

Оранжевым показан ранний замер на одной станции, бирюзовым — пара с оптимизациями. Для DeepSeek одиночного замера нет.

<a href="RESULTS.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/station-speed-small-ru-vafa1eb108250.svg">
  <img src="assets/station-speed-ru-v984aa32cbd92.svg" alt="Медиана API для ответов по 320 токенов на одной станции и на настроенной паре. Для DeepSeek есть только парный замер." width="100%">
</picture>
</a>

[Скорости и задержки](RESULTS.ru.md) · [Веса и окна контекста](MODELS.ru.md) · [Повторить тест API](experiments/verified-drafts/api/README.md#repeat-the-chart-test)

## Что дали патчи

<!-- patch-speed -->
**28 мин 54 с → 25 мин 02 с на 448 запросов в каждой версии** (-13,41%). Совпали все 448 пар ответов. Обе сборки прошли 359 проверок.
<!-- /patch-speed -->

Обе сборки работали на **тех же двух GPU** с одинаковыми весами, квантованием и настройками. Во второй включены патчи основного профиля, начиная с проверки черновиков. Режим для длинных диалогов измерен отдельно. Полосы показывают скорость генерации. Общее время включает обработку запроса и передачу ответа.

<a href="experiments/engine-pairs/README.ru.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/patch-speed-small-ru-v027101cacfbf.svg">
  <img src="assets/patch-speed-ru-vf29616e3e57f.svg" alt="Скорость движка до и после патчей C++ и HIP на тех же двух GPU с одинаковыми весами и настройками. По 56 запросов на сборку для каждой модели." width="100%">
</picture>
</a>

<!-- response-cost -->
Полное время по задачам · Вызовы инструментов **-47,34%**, обработка данных и правки **-17,53%**, свободная генерация текста и кода **-0,18%**.
<!-- /response-cost -->

На графиках разные задания и способы замера. Сравнивайте проценты в пределах одного графика.

[Прирост по моделям и интервалы](experiments/engine-pairs/README.ru.md) · [Время по задачам](PATCHES.ru.md#время-по-задачам) · [Исходники и порядок патчей](PATCHES.ru.md) · [Кэш DeepSeek и патч Muse](experiments/dialogue/README.ru.md#возврат-к-ветке-с-1-гиб)

## Запуск

1. [Подготовьте обе станции](docs/README.ru.md) и [выберите модель](MODELS.ru.md).
2. [Соберите инструменты](docs/BUILD.md), [проверьте веса](docs/WEIGHTS.md) и [запустите пару](docs/RUN.md).
3. [Повторите сравнение сборок](experiments/engine-pairs/README.ru.md) или [разберите отдельные оптимизации](LAB.ru.md).

[Архивные профили](ARCHIVE.ru.md) · [Лицензия](LICENSE) · [Лицензии зависимостей](LICENSES/)
