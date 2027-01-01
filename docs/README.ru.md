# Первый запуск

**[English](README.md) · [Главная](../README.ru.md) · [Модели](../MODELS.ru.md) · [C++ и HIP](../PATCHES.ru.md) · [Замеры](../RESULTS.ru.md) · [Опыты](../LAB.ru.md) · [Архив](../ARCHIVE.ru.md)**

**Для проверки замеров на CPU** достаточно первого шага. **Для запуска модели** пройдите шаги 1–4 на двух одинаковых станциях с Linux. В примере выбрана Qwen4 35B A3B. Для другой конфигурации поменяйте и модель, и профиль.

## 1. Сборка инструментов

Начните в корне репозитория. Нужны компилятор C++20, CMake 3.20 или новее, Ninja, libcurl, OpenSSL и nlohmann/json. Для GPU-движка есть [отдельный список зависимостей](BUILD.md#linux-prerequisites).

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
native/build/pages --check
~~~

Последняя команда пересчитает таблицы и диаграммы по опубликованным данным и проверит локальные ссылки. [Инструкция для отдельной модели](../experiments/engine-pairs/README.ru.md) позволяет сверить числа без загрузки весов.

## 2. Модель и профиль

Идентификатор модели указывает на каталог [с описанием весов и настройками](../MODELS.ru.md). Имя профиля выбирает [набор патчей](../PATCHES.ru.md). На странице модели проверьте квантование, черновую модель и контекст. У каждой станции своя память. Из одинаковых файлов на двух дисках каждый GPU может загрузить свою часть тензоров.

~~~bash
model=qwen4-35b-a3b
profile=qwen4-gufo-pair
export ROOT="$HOME/strix-data"
native/build/prepare --profile "$profile" --check
native/build/weights plan "$model" "$ROOT"
~~~

Команда prepare проверяет входные файлы патчей. Команда weights печатает план загрузки. Сверьте место на каждом диске, пройдите [подготовку весов](WEIGHTS.md#pinned-downloads) и [преобразование вспомогательной модели Qwen4](WEIGHTS.md#qwen4-tool-draft). Храните веса отдельно от исходников.

## 3. Одинаковая сборка на двух станциях

На обеих станциях выполните команды в той же оболочке, что и на шаге 2. Выберите новые каталоги. Подготовка сверит ревизии, применит патчи в нужном порядке и проверит полученные файлы. Для GLM и остальных движков используйте [инструкции выбранного профиля](../experiments/verified-drafts/README.ru.md#подготовка-ускоренных-движков).

~~~bash
export SRC_DIR="$PWD/work/$profile"
export BUILD_DIR="$PWD/build/$profile"
native/build/prepare --profile "$profile" --out "$SRC_DIR"
bash tools/build.sh gufo-rx4
~~~

В профиль уже входят нужные патчи. Ручные команды из отдельных экспериментов предназначены для воспроизведения ранних сборок. Повторное применение этих патчей приведёт к ошибке.

## 4. Запуск и проверка пары

По [руководству запуска](RUN.md) проверьте USB4, локальные адреса и данные на обоих узлах. В [инструкции для Qwen4](../models/qwen4-35b-a3b/) используйте пути к собранным версиям. Узел A управляет сеансом HTTP, B выполняет свою часть. Оставьте сервис в изолированной сети.

После [настройки сети, токена и туннеля](RUN.md#2a-gufo-and-muse) проверьте команды в той же оболочке, что на шаге 3. В `RAIL` укажите местное устройство. Установите `ROLE=rank0` на A и `ROLE=rank1` на B. На обеих станциях проверьте путь к сборке и параметр `line8`.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch "$model" "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$BUILD_DIR" --read-ahead line8
~~~

Для запуска добавьте `--run` в конец команды. Сначала запустите rank 0, затем rank 1. Оставьте оба процесса работать. Проверку API выполните в отдельном терминале.

На A передайте в `--model` идентификатор из ответа сервера. В примере указан стандартный Qwen4 на порту 8080. Имя профиля нужно при сборке. Для каждого запуска используйте новое имя выходного файла.

~~~bash
curl --fail --silent --show-error http://127.0.0.1:8080/v1/models
native/build/bench --model qwen4-35b-a3b --family qwen --port 8080 --suite smoke --out qwen4-smoke.jsonl
~~~

[Тест API](../experiments/verified-drafts/api/README.md#repeat-the-chart-test) · [Две сборки](../experiments/verified-drafts/README.ru.md#сравнение-двух-сборок) · [Инструменты клиента](../native/)
