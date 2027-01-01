# Результаты замеров

**[English](RESULTS.md) · [Главная](README.ru.md) · [Запуск](docs/README.ru.md) · [Модели](MODELS.ru.md) · [C++ и HIP](PATCHES.ru.md) · [Опыты](LAB.ru.md) · [Архив](ARCHIVE.ru.md)**

[API](#один-поток-на-двух-станциях) · [Задержка](#время-ответа) · [Движок](#две-сборки-на-той-же-паре) · [Качество](#длинный-контекст-и-качество) · [DeepSeek](#deepseek-с-двумя-окнами-контекста) · [Методика](#методика)

## Один поток на двух станциях

Скорость в таблице — **медиана API в токенах в секунду** после первого токена. Взяли одиночный результат из ранних замеров каждой модели и последний опубликованный замер пары. На сопоставимых профилях задания и длина ответа одинаковые. Прирост рассчитан по неокруглённым медианам двух конфигураций. Для DeepSeek нет одиночного замера.

<!-- results -->
| Модель | Квантование | Окно | Одна | Две | Прирост | Первый токен |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) | UD-Q4_K_XL | 1M | 104,66 | **128,16** | +22,46% | 68 мс |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) | UD-Q4_K_XL | 1M | 101,32 | **123,84** | +22,22% | 67 мс |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) | GSQ-RCO Q2_0 | 256K | 65,87 | **93,04** | +41,26% | 181 мс |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) | UD-Q4_K_XL | 256K | 56,83 | **76,98** | +35,45% | 176 мс |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | INT4 | 1M | 31,33 | **43,81** | +39,83% | 396 мс |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) | UD-Q2_K_XL | 1M | — | **42,68** | — | 250 мс |
| [GLM-5.3 Flash](models/glm53-flash/) | AJ-IQ2_XXS | 1M | 20,34 | **35,64** | +75,26% | 647 мс |
| [Qwen3.8-27B](models/qwen38-27b/) | UD-Q4_K_XL | 256K | 26,14 | **33,86** | +29,52% | 322 мс |
<!-- /results -->

Окно показывает настроенную ёмкость контекста. В последнем столбце указана медиана времени до первого токена на паре. По названию модели открываются настройки и файлы замеров.

<!-- current-api -->
**[Повторный тест API](experiments/verified-drafts/api/) на установленных сборках** — Qwen4 35B Uncensored, Qwen4 35B A3B, Qwen3.8 Flash Next Q2, Qwen3.8 Flash Next Q4, Muse Glimmer 1.5 30B, DeepSeek V4.1 Flash, GLM-5.3 Flash, Qwen3.8 27B.
<!-- /current-api -->

## Время ответа

Обе задержки считаются от отправки запроса. Для полного времени таймер останавливается на последнем токене. Тестовый клиент работает на первой станции, поэтому здесь нет задержки сети до внешнего клиента.

<picture>
  <source media="(max-width: 600px)" srcset="assets/api-latency-small-ru-v7cab115cd883.svg">
  <img src="assets/api-latency-ru-v3011906ead14.svg" alt="До первого токена и до конца ответа в 320 токенов по моделям." width="100%">
</picture>

Для длинных диалогов отдельно измерили [возврат к ветке и прямое продолжение](experiments/dialogue/README.ru.md#возврат-к-ветке-с-1-гиб). В той серии кэш может ускорить повторный запрос. Здесь оставили исходный режим, чтобы сравнить одинаковые условия.

## Две сборки на той же паре

В [прямом сравнении движков](experiments/engine-pairs/README.ru.md) зафиксированы веса и параметры запуска. Для каждого профиля проверили 28 заданий дважды на каждой сборке. Во втором проходе поменяли порядок сборок. Последний столбец ниже показывает все выходные токены, делённые на общее время генерации по таймеру движка. Учитываются и ошибочные ответы на задания с кодом, инструментами и текстом. [Разбор изменений C++](PATCHES.ru.md).

<details>
<summary>Сопоставить результаты API и движка</summary>

<picture>
  <source media="(max-width: 600px)" srcset="assets/throughput-small-ru-v7e1eb3b9b24d.svg">
  <img src="assets/throughput-ru-va9febaade79b.svg" alt="Сводка. Медиана API и скорость движка на смешанных заданиях." width="100%">
</picture>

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
<!-- /models -->

</details>

## Длинный контекст и качество

На длинном вводе скорость измеряли около границы контекста. DeepSeek восстановил три записи в ответе из десяти токенов, поэтому его скорость в этой колонке пропущена. Последние два столбца получены в отдельных сериях по 24 задания на точное совпадение. Проверяли арифметику, чтение кода и структурированные ответы.

<!-- quality -->
| Пара | Токенов на входе | На длинном вводе, ток/с | Обычный | С рассуждением |
| :-- | --: | --: | --: | --: |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) · UD-Q4_K_XL | 1,045,294 | 84,55 | 8/24 | 22/24 |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) · UD-Q4_K_XL | 1,045,294 | 89,58 | 6/24 | 21/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) · GSQ-RCO Q2_0 | 260,842 | 72,94 | 11/24 | 24/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) · UD-Q4_K_XL | 260,842 | 70,02 | 15/24 | 23/24 |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · INT4 | 1,045,426 | 12,12 | 11/24 | 24/24 |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) · UD-Q2_K_XL | 1,045,271 | — | 15/24 | 24/24 |
| [GLM-5.3 Flash](models/glm53-flash/) · AJ-IQ2_XXS | 1,045,294 | 15,84 | 11/24 | 21/24 |
| [Qwen3.8-27B](models/qwen38-27b/) · UD-Q4_K_XL | 260,842 | 16,72 | 11/24 | 24/24 |
<!-- /quality -->

[Поиск в контексте](models/deepseek-v41-flash/retrieval.json) · [Проверки DeepSeek на 131K](models/deepseek-v41-flash/checks.json) · [Исправление ошибок](experiments/repair/) · [Архивные модели](ARCHIVE.ru.md)

## DeepSeek с двумя окнами контекста

<!-- deepseek -->
[Рабочий API](experiments/verified-drafts/api/deepseek-v41-flash.json) · **42,68 ток/с** по медиане 20 ответов. Окно 1М, температура 0, рассуждение выключено. Первый токен за 250 мс по медиане.

По общему времени генерации код дал **61,97** ток/с, обычный текст **39,18**, весь набор **45,94**. Порог 50 ток/с достигнут в 8 из 8 ответов с кодом и 0 из 12 текстовых ответов.
<!-- /deepseek -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-ru-v5bee11428a7a.svg">
  <img src="assets/deepseek-1214-ru-vf326227bb721.svg" alt="DeepSeek Flash на коде и обычных текстах. Отдельно показана общая скорость." width="100%">
</picture>

### Исходный движок на 131K и 1M

В раннем эксперименте меняли только окно контекста на той же паре станций. Для [новой серии API](experiments/verified-drafts/api/deepseek-v41-flash.json) использовали другую сборку.

**[131K](models/deepseek-v41-flash/speed.json)** · На 20 ответах длиной в 320 токенов суммарная скорость составила 57,75 ток/с на коде, 35,12 на обычном тексте и 41,65 по всему набору. Медиана — 38,98 ток/с. [Изменение загрузчика](experiments/deepseek-load/) сократило среднее время запуска со 158,80 до 67,70 с.

**[1M](models/deepseek-v41-flash/speed-1m.json)** · На тех же коротких ответах получилось 58,11 ток/с на коде, 34,90 на тексте и 41,54 по всему набору. [Настройки обоих узлов](models/deepseek-v41-flash/preset.json).

## Методика

- Прогрев и [десять запросов](bench/prompts.json) сначала в прямом, затем в обратном порядке. У Muse только обратный проход. В каждом ответе 320 токенов при нулевой температуре.
- Для каждого ответа делим 319 на число секунд между первым и последним событиями токенов. В таблице API указана медиана этих скоростей. Для суммарной скорости API делим общее число интервалов между токенами на их суммарное время.
- В тесте скорости рассуждения выключены. Ограничение длины даёт замер генерации. Завершение задачи проверяем отдельно.
- В обычном режиме на проверку качества отведено 112 токенов, с рассуждением — 1 024. Обрезанные ответы и лишний текст считаются ошибками.
- 256K означает 262 144 токена, 1M — 1 048 576. Станции соединены двумя прямыми линиями USB4 и отдельным сетевым интерфейсом.

[Клиент и проверки](native/) · [Как повторить тест API](experiments/verified-drafts/api/README.md#repeat-the-chart-test) · [Все эксперименты](LAB.ru.md)
