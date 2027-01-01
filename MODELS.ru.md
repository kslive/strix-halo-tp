# Модели и изменения в движках

**[English](MODELS.md) · [Главная](README.ru.md) · [Запуск](docs/README.ru.md) · [C++ и HIP](PATCHES.ru.md) · [Замеры](RESULTS.ru.md) · [Опыты](LAB.ru.md) · [Архив](ARCHIVE.ru.md)**

[Память на двух станциях](#память-deepseek-на-двух-станциях) · [Сборка](docs/BUILD.md) · [Веса](docs/WEIGHTS.md) · [Запуск](docs/RUN.md) · [Версии движков](engines/lock.json)

## Сборки и результаты

На странице модели есть список весов и параметры запуска. В столбце API указана медиана [основного теста](RESULTS.ru.md) с ответами по 320 токенов. Последний столбец ведёт к отдельному опыту на двух станциях. У большинства моделей это опережающее чтение, у DeepSeek — повторные правки. Суммарный эффект изменений показан [в сравнении сборок](PATCHES.ru.md#порядок-патчей-по-моделям).

<!-- model-index -->
| Модель · окно | API, ток/с | Рабочие настройки | Сравнение на стенде |
| :-- | --: | :-- | :-- |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | **128,16** | [`size3`](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) | [`size3` · +7,62%](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | **123,84** | [`line8`](models/qwen4-35b-a3b/#matched-engine-tests) | [`line8` · +3,26%](models/qwen4-35b-a3b/#matched-engine-tests) |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | **93,04** | [`line6`](models/qwen38-flash-next-q2/#matched-engine-tests) | [`line6` · +1,73%](models/qwen38-flash-next-q2/#matched-engine-tests) |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | **76,98** | [`width-fixed`](models/qwen38-flash-next-q4/#matched-engine-tests) | [`width-fixed` · +2,87%](models/qwen38-flash-next-q4/#matched-engine-tests) |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | **43,81** | [`stride-draft`](models/muse-glimmer-15-30b/#matched-engine-tests) | [`stride-draft` · +1,15%](models/muse-glimmer-15-30b/#matched-engine-tests) |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | **42,68** | [DSpark](models/deepseek-v41-flash/#run-it) | [Повторяющиеся правки](experiments/repeated-edits/README.ru.md) |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | **35,64** | [`read8`](models/glm53-flash/#matched-engine-tests) | [`read8` · +0,88%](models/glm53-flash/#matched-engine-tests) |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | **33,86** | [`both-full`](models/qwen38-27b/#matched-engine-tests) | [`both-full` · +1,53%](models/qwen38-27b/#matched-engine-tests) |
<!-- /model-index -->

[Пример с Qwen4](docs/README.ru.md) · [Порядок патчей](PATCHES.ru.md) · [GLM-5.4, Qwen3.5 397B и MiniMax](ARCHIVE.ru.md)

## Память DeepSeek на двух станциях

Копии на дисках позволяют станциям читать данные параллельно. В памяти каждый GPU хранит свою часть матриц экспертов и выполняет вычисления над ней. [При загрузке](experiments/paired-load/README.ru.md#что-передаётся-по-сети) первая станция помогает второй, читая часть её данных со своего SSD и передавая их по RDMA.

<!-- device-memory -->
На каждом SSD лежит **317,29 ГиБ**. Это [семь файлов модели, черновик и проектор для изображений](models/deepseek-v41-flash/weights.json). Седьмой файл занимает **125,89 ГиБ**. Он содержит таблицу Engram, из которой Gufo читает строки по запросу.

| GPU · ГиБ | Доступно HIP | Без кэша веток | Лимит 1 ГиБ |
| :-- | --: | --: | --: |
| A · rank 0 | 122,00 | 107,03 | **107,92** |
| B · rank 1 | 122,00 | 102,74 | **103,62** |
<!-- /device-memory -->

У каждого GPU свой лимит HIP. Два правых столбца показывают, сколько памяти было занято после загрузки, включая веса, черновик и буферы. Повторили тест в обратном порядке и получили те же значения. По мере заполнения контекста расход памяти может измениться.

[Показания HIP](models/deepseek-v41-flash/memory.json) · [Что дал кэш в диалоге](experiments/dialogue/README.ru.md#возврат-к-ветке-с-1-гиб) · [Проверка расчёта на C++](models/deepseek-v41-flash/memory.hpp)

## Изменения в исходных движках

| Модель | Исходники | Что меняли |
| :-- | :-- | :-- |
| [Qwen4 35B](models/qwen4-35b-a3b/) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L3306) | Разделили вычисления для выходного слоя черновика, подобрали длину проверки, подключили DBlaze для инструментов |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) | [Gufo · HIP](engines/gufo/engine.patch#L3306) | Использовали тот же механизм проверки кандидатов с одним черновиком DFlash2 |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5893) | Написали обработку экспертов в Q2_0 и перепаковали только вспомогательные тензоры |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) | [RX4](engines/gufo/rx4.patch) + [Gufo · HIP](engines/gufo/engine.patch#L5697) | Совместили часть вычислений на двух узлах и отбор кандидатов |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | [Gufo + Muse · HIP](engines/muse/engine.patch#L231) | Изменили размещение ключей и значений для attention, разделили выходной слой |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) | [RX4](engines/gufo/rx4.patch) + [Загрузчик C++](experiments/deepseek-load/) + [DSpark](experiments/deepseek-overlap/README.ru.md) | Станции [делят часть чтений с SSD](experiments/paired-load/README.ru.md). При нулевой температуре модель проверяет [прогнозы полей](experiments/field-transfer/README.ru.md) и [правок](experiments/repeated-edits/README.ru.md) по уже выданному тексту. |
| [GLM-5.3 Flash](models/glm53-flash/) | [Laguna · HIP](engines/laguna/engine.patch#L842) | Разделили экспертов по узлам, совместили передачу результатов с работой общей ветви, добавили HIP-ядра для Q4_K |
| [Qwen3.8 27B](models/qwen38-27b/) | [Gufo · HIP](engines/gufo/engine.patch#L635) | Добавили ядро WMMA и транспонированный буфер значений под контекст 262 144 |

## Что получилось при повторной сборке 35B

[Как делится работа между станциями](models/qwen4-35b-a3b/#what-changed) · Для генерации без сэмплирования обе станции считают скрытые состояния черновика. Для полного словаря каждая оценивает 124 160 строк из 248 320. Первая станция сверяет состояния и объединяет кандидатов, а основная модель проверяет предложенные токены.

[Собрали Gufo RX4 из исходников и запустили клиент с GitHub на двух станциях.](models/qwen4-35b-a3b/#public-rebuild) Медиана **118,43 ток/с** против исходных 121,67. По всей серии разница составила 0,17%. Вердикты совпали на всех 48 заданиях, в том числе на ошибочных ответах. В папке есть данные по 75 запросам, включая разогрев и контрольные вопросы.

## Конфигурация пары

Первый процесс принимает HTTP-запрос и согласует вычисления со вторым. Gufo передаёт части тензоров по RDMA. Для служебного трафика используется отдельная сеть.

[Выбор движка и версии патчей](MODELS.md#engine-patches) · [Проверка скорости](RESULTS.ru.md) · [Параметры запроса](experiments/effort/)

Для изменений [Strix](LICENSES/strix/) и [Trellis](LICENSES/strix-trellis/) действует Apache-2.0. [MIT](LICENSE) применяется к собственным инструментам и документации. Отдельный патч драйвера USB4 распространяется по [GPL-2.0](LICENSES/driver/LICENSE). У стороннего кода и весов свои лицензии.
