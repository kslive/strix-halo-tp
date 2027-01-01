# Прогноз повторяющихся правок

[English](README.md) · [Обзор](../../README.ru.md)

Для каждой модели сравниваем две сборки на одних и тех же входных данных. Когда в ответе повторяется одна замена, движок предлагает её следующие вхождения. Основная модель проверяет каждый предложенный токен. На графике указано суммарное время ответа, включая чтение входа и ошибки. Скорость свободной генерации измеряется отдельно.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-time-small-ru-v2d63cbdcf2ba.svg">
  <img alt="Время на 12 повторяющихся правок до и после изменения движка. Приведены результаты на 63 обычных запросах." src="../../assets/cursor-time-ru-vbd86e68f3836.svg" width="100%">
</picture>

<!-- cursor-table -->
| Модель | 12 правок, с | Изменение | 10 контрольных | 63 обычных | Все 85 | Верно |
|:--|--:|--:|--:|--:|--:|--:|
| Qwen4 35B A3B | 32,75 → 25,59 | −21,86% | −1,68% | −0,72% | −4,28% | 72/85 |
| DeepSeek V4.1 Flash | 83,99 → 76,83 | −8,52% | +0,43% | −0,87% | −2,27% | 69/85 |
| Qwen3.8 Flash Next Q2 | 53,06 → 42,70 | −19,52% | +0,55% | +0,10% | −3,43% | 65/85 |
| GLM-5.3 Flash | 144,98 → 111,58 | −23,04% | +0,14% | −0,55% | −4,98% | 73/85 |
| Muse Glimmer 1.5 30B | 42,26 → 38,79 | −8,21% | −0,11% | +0,12% | −0,79% | 75/85 |
| Qwen3.8 Flash Next Q4 | 60,91 → 41,94 | −31,14% | −0,36% | −2,88% | −7,92% | 72/85 |

### Насколько результат зависит от одного типа правок

На каждый вид правки приходится два задания. Считаем, на скольких видах правок новая версия быстрее в сумме и на скольких она быстрее в обоих заданиях. Затем по очереди убираем каждый вид правки и показываем диапазон изменений суммарного времени на оставшихся десяти заданиях. В последней колонке дано среднее время до первого токена на всех двенадцати.

| Модель | Быстрее в сумме | Быстрее в обоих | Без одного вида | Первый токен, мс |
|:--|--:|--:|--:|--:|
| Qwen4 35B A3B | 6/6 | 6/6 | −24,80% … −19,24% | 435,4 → 434,8 |
| DeepSeek V4.1 Flash | 5/6 | 4/6 | −9,81% … −7,11% | 696,9 → 683,9 |
| Qwen3.8 Flash Next Q2 | 6/6 | 6/6 | −22,10% … −17,62% | 667,8 → 669,4 |
| GLM-5.3 Flash | 6/6 | 6/6 | −24,07% … −20,79% | 1588,3 → 1593,7 |
| Muse Glimmer 1.5 30B | 6/6 | 6/6 | −8,59% … −7,77% | 1169,6 → 1177,8 |
| Qwen3.8 Flash Next Q4 | 6/6 | 6/6 | −34,91% … −29,11% | 690,7 → 690,6 |
<!-- /cursor-table -->

В первой таблице показано, как изменилось полное время ответа. Минус означает, что задача заняла меньше времени. Для каждой модели проверены 12 правок, 10 контрольных и 63 обычных запроса. В обоих порядках запуска сравниваются ответы. Совпадать могут и ошибочные ответы. В колонке «Верно» указано число пройденных проверок из 85.

## Как строится черновик

В [версии для DeepSeek](../repeated-edits/README.ru.md) позицию в исходном тексте сообщает механизм копирования. На других движках [позицию можно восстановить](cursor.hpp) по последним подтверждённым токенам. Поиск ограничен 4 096 токенами исходного текста. Для каждой позиции сравнивается до 96 токенов. Если найдено больше 32 позиций или лучшее совпадение неоднозначно, прогноз пропускается.

Оба варианта используют [одни и те же правила замены](../repeated-edits/rewrite.hpp). Изменение уже должно встретиться в двух разных местах текущего ответа. Противоречия блокируют повторное применение. Движок не содержит подсказок к заданиям и не переносит найденные замены между запросами.

Если одна замена зависит от другой, [алгоритм](paired.hpp) сопоставляет до 512 последних токенов ответа с исходным текстом. Когда правило затрагивает и фразы, которые нужно сохранить, движок ищет связанную с ним более раннюю правку. Связь должна повториться минимум дважды и объяснить, почему одинаковые фразы иногда остаются без изменений. Если объяснений несколько, алгоритм отказывается от такой связи. Перед незнакомым вариантом повторяющейся правки он сокращает черновик. Для этого нужны только токены текущего запроса.

После поля переменной длины место вставки иногда удаётся определить по токенам справа. Для этого нужны минимум три примера с одной и той же предшествующей правкой и два постоянных соседних токена справа. При противоречии или двух возможных связях движок пропускает такую вставку.

**Muse** иногда теряет позицию, если блок завершился внутри изменённой фразы. [Код на C++](muse.patch) восстанавливает продолжение с пяти позиций на 8, 12, 16, 24 и 32 токена назад. Каждый прогноз должен точно воспроизвести уже выданный отрезок до текущего токена включительно. Для передачи на GPU нужны как минимум два одинаковых полных прогноза следующего блока. Если хотя бы два полных прогноза расходятся, движок отказывается от подстановки. GPU проверяет до 15 токенов за проход при одном запросе с жадным декодированием без ограничений.

**GLM 5.3 Flash** использует пять перекрывающихся прогнозов. [Патч C++](glm.patch) требует двух одинаковых продолжений и точного совпадения всех промежуточных токенов. Прогнозы доступны только при жадном декодировании без штрафов, принудительных токенов или грамматики. Лимит рассуждений сохраняется. Механизм выбора токена проверяет каждое предложение и может отклонить его на любом шаге.

**Qwen3.8 Flash Next Q2** проходит дополнительную проверку. На файле из 42 строк предыдущая версия пропустила одну запись. У неё совпало 108 из 109 ответов, а правильных стало на один меньше. Эту сборку отклонили. Теперь перед длинным прогнозом движок скрывает последние 63 подтверждённых токена, восстанавливает их по более раннему контексту и сверяет по одному. При несовпадении продолжает штатный декодер. Проверка на CPU использует только текущий запрос и обходится без дополнительного запуска модели. Каждый новый блок по-прежнему проверяет GPU. Совпадение на тестах не гарантирует совпадения на любых данных.

На Qwen4 и Flash Next алгоритм работает при нулевой температуре, когда нет ограничений формата, режима инструментов, лимита рассуждений и запроса логарифмов вероятностей. Штрафы за повторы могут изменить выбор токена. Штатный механизм на GPU учитывает штрафы запроса на каждом шаге с учётом уже проверенной части блока. При первом несовпадении остаток черновика отбрасывается. Другие режимы семплирования работают по-прежнему.

В новом сравнении для DeepSeek [прежний прогноз правок](../repeated-edits/README.ru.md) включён в обеих сборках. [Алгоритм на C++](deepseek/cursor.hpp) сначала ищет совпадение по последним токенам. Если замена захватывает текущий токен, алгоритм может отступить на шесть позиций и восстановить совпадение. Все промежуточные токены должны совпасть, включая текущий. Совпадающий черновик можно продлить. При разногласии алгоритм начинает на 16 позиций раньше. Он должен без подсказки восстановить все 16 токенов до текущего включительно и снова предложить тот же спорный фрагмент. Окончательный выбор делает модель. Исходное сравнение сохранено в отдельном отчёте.

## Qwen4 35B A3B

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-a3b-small-ru-v6a0388782b07.svg">
  <img alt="Qwen4 35B A3B · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-a3b-ru-v32bd919359a8.svg" width="100%">
</picture>

[C++](a3b.patch) · [85 ответов](a3b.json) · [56 замеров движка](results/a3b.json)

<!-- cursor-data-a3b -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 12/12 | 32,747 → 25,588 | −21,86% | −20,38% | −23,44% | −21,86% | 12/12 |
| Контроль | 8/10 | 16,992 → 16,706 | −1,68% | −0,66% | −2,69% | −2,04% | 5/10 |
| Смешанные | 52/63 | 149,147 → 148,072 | −0,72% | −0,22% | −1,89% | −0,57% | 32/63 |
| Всего | 72/85 | 198,886 → 190,366 | −4,28% | −2,88% | −6,92% | −4,41% | 49/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 3,936 → 3,923 | −0,32% |
| Python · вызовы | 2/2 | 5,384 → 3,490 | −35,18% |
| TS · маршруты | 2/2 | 4,615 → 3,305 | −28,40% |
| SQL · имена таблиц | 2/2 | 7,012 → 5,172 | −26,24% |
| Русские ресурсы | 2/2 | 6,425 → 5,647 | −12,10% |
| Kotlin · метрики | 2/2 | 5,375 → 4,051 | −24,63% |

Медианное время правки 2,61 → 1,96 с. Медиана изменений времени по парам −25,65%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −24,80% до −19,24%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-a3b -->

## DeepSeek V4.1 Flash

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-deepseek-small-ru-v78fe8ecc940f.svg">
  <img alt="DeepSeek V4.1 Flash · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-deepseek-ru-v1d90a58dc5ea.svg" width="100%">
</picture>

[C++](deepseek.patch) · [85 ответов](deepseek.json) · [56 замеров движка](results/deepseek.json)

<!-- cursor-data-deepseek -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 12/12 | 83,991 → 76,835 | −8,52% | −9,01% | −8,03% | −8,52% | 10/12 |
| Контроль | 6/10 | 43,287 → 43,472 | +0,43% | +0,56% | +0,29% | +0,52% | 2/10 |
| Смешанные | 51/63 | 292,395 → 289,855 | −0,87% | −1,67% | +0,57% | −1,02% | 31/63 |
| Всего | 69/85 | 419,673 → 410,162 | −2,27% | −2,70% | −1,63% | −2,45% | 43/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 16,301 → 14,191 | −12,94% |
| Python · вызовы | 2/2 | 12,786 → 11,836 | −7,43% |
| TS · маршруты | 2/2 | 10,151 → 10,238 | +0,86% |
| SQL · имена таблиц | 2/2 | 18,153 → 15,681 | −13,62% |
| Русские ресурсы | 2/2 | 12,707 → 12,408 | −2,36% |
| Kotlin · метрики | 2/2 | 13,893 → 12,481 | −10,16% |

Медианное время правки 6,58 → 6,24 с. Медиана изменений времени по парам −8,23%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −9,81% до −7,11%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-deepseek -->

## Qwen3.8 Flash Next Q2

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-flash-q2-small-ru-vefa079450617.svg">
  <img alt="Qwen3.8 Flash Next Q2 · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-flash-q2-ru-v83368e334122.svg" width="100%">
</picture>

[C++](flash-q2.patch) · [85 ответов](flash-q2.json) · [56 замеров движка](results/flash-q2.json)

<!-- cursor-data-flash-q2 -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 12/12 | 53,059 → 42,702 | −19,52% | −22,57% | −16,32% | −19,52% | 12/12 |
| Контроль | 4/10 | 22,855 → 22,980 | +0,55% | +0,85% | +0,25% | +0,63% | 4/10 |
| Смешанные | 49/63 | 215,777 → 215,999 | +0,10% | 0,00% | +0,35% | +0,12% | 27/63 |
| Всего | 65/85 | 291,690 → 281,681 | −3,43% | −3,17% | −3,92% | −3,83% | 43/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 6,592 → 6,503 | −1,35% |
| Python · вызовы | 2/2 | 8,849 → 6,281 | −29,02% |
| TS · маршруты | 2/2 | 7,592 → 6,265 | −17,48% |
| SQL · имена таблиц | 2/2 | 11,351 → 9,146 | −19,42% |
| Русские ресурсы | 2/2 | 10,242 → 7,988 | −22,02% |
| Kotlin · метрики | 2/2 | 8,432 → 6,520 | −22,68% |

Медианное время правки 4,27 → 3,27 с. Медиана изменений времени по парам −18,73%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −22,10% до −17,62%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-flash-q2 -->

## GLM-5.3 Flash

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-glm-small-ru-va233e8b754a8.svg">
  <img alt="GLM-5.3 Flash · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-glm-ru-v58e61ff6b347.svg" width="100%">
</picture>

[C++](glm.patch) · [85 ответов](glm.json) · [56 замеров движка](results/glm.json)

<!-- cursor-data-glm -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 11/12 | 144,981 → 111,578 | −23,04% | −23,03% | −23,05% | −23,40% | 12/12 |
| Контроль | 8/10 | 66,077 → 66,168 | +0,14% | +0,16% | +0,12% | +0,17% | 3/10 |
| Смешанные | 54/63 | 515,545 → 512,696 | −0,55% | −0,37% | −0,93% | −0,60% | 27/63 |
| Всего | 73/85 | 726,604 → 690,442 | −4,98% | −3,97% | −6,66% | −5,01% | 42/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 24,717 → 19,607 | −20,67% |
| Python · вызовы | 2/2 | 23,927 → 15,695 | −34,40% |
| TS · маршруты | 2/2 | 17,964 → 15,136 | −15,74% |
| SQL · имена таблиц | 2/2 | 28,786 → 22,318 | −22,47% |
| Русские ресурсы | 2/2 | 25,042 → 19,987 | −20,18% |
| Kotlin · метрики | 1/2 | 24,546 → 18,834 | −23,27% |

Медианное время правки 12,34 → 9,77 с. Медиана изменений времени по парам −20,83%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −24,07% до −20,79%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-glm -->

## Muse Glimmer 1.5 30B

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-muse-small-ru-v77335e485370.svg">
  <img alt="Muse Glimmer 1.5 30B · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-muse-ru-vf2c97a3092a4.svg" width="100%">
</picture>

[C++](muse.patch) · [85 ответов](muse.json) · [56 замеров движка](results/muse.json)

<!-- cursor-data-muse -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 12/12 | 42,257 → 38,786 | −8,21% | −8,47% | −7,96% | −8,21% | 12/12 |
| Контроль | 8/10 | 43,761 → 43,713 | −0,11% | +0,05% | −0,27% | −0,06% | 6/10 |
| Смешанные | 55/63 | 311,444 → 311,826 | +0,12% | +0,58% | −0,79% | +0,13% | 39/63 |
| Всего | 75/85 | 397,463 → 394,326 | −0,79% | −0,23% | −1,74% | −0,82% | 57/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 8,013 → 7,203 | −10,12% |
| Python · вызовы | 2/2 | 6,524 → 5,958 | −8,69% |
| TS · маршруты | 2/2 | 5,943 → 5,472 | −7,92% |
| SQL · имена таблиц | 2/2 | 8,678 → 7,991 | −7,91% |
| Русские ресурсы | 2/2 | 6,564 → 6,031 | −8,12% |
| Kotlin · метрики | 2/2 | 6,535 → 6,132 | −6,17% |

Медианное время правки 3,28 → 3,05 с. Медиана изменений времени по парам −8,23%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −8,59% до −7,77%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-muse -->

## Qwen3.8 Flash Next Q4

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/cursor-flash-q4-small-ru-vb3d3c6e75e6a.svg">
  <img alt="Qwen3.8 Flash Next Q4 · время на шесть видов правок, по два задания на строку." src="../../assets/cursor-flash-q4-ru-v46a98f72c6ee.svg" width="100%">
</picture>

[C++](flash-q4.patch) · [85 ответов](flash-q4.json) · [56 замеров движка](results/flash-q4.json)

<!-- cursor-data-flash-q4 -->
| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |
|---|---:|---:|---:|---:|---:|---:|---:|
| Правки | 12/12 | 60,909 → 41,944 | −31,14% | −34,32% | −27,72% | −31,14% | 12/12 |
| Контроль | 6/10 | 26,310 → 26,216 | −0,36% | −0,96% | +0,25% | −0,31% | 3/10 |
| Смешанные | 54/63 | 240,977 → 234,037 | −2,88% | −3,90% | −0,43% | −2,93% | 45/63 |
| Всего | 72/85 | 328,196 → 302,197 | −7,92% | −8,18% | −7,42% | −8,13% | 60/85 |

| Правка | Прошли | Сумма секунд A → B | Изменение |
|---|---:|---:|---:|
| Swift · варианты | 2/2 | 6,781 → 6,710 | −1,05% |
| Python · вызовы | 2/2 | 9,701 → 5,884 | −39,35% |
| TS · маршруты | 2/2 | 8,889 → 5,796 | −34,80% |
| SQL · имена таблиц | 2/2 | 13,235 → 8,907 | −32,70% |
| Русские ресурсы | 2/2 | 12,460 → 7,598 | −39,02% |
| Kotlin · метрики | 2/2 | 9,843 → 7,049 | −28,38% |

Медианное время правки 4,78 → 3,43 с. Медиана изменений времени по парам −32,75%. Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от −34,91% до −29,11%. Так можно оценить влияние состава выборки.
<!-- /cursor-data-flash-q4 -->

## Ещё шесть видов правок

В каждом входном файле 42 записи. Первые 12 пар помогли найти замедление на правке путей. На итоговой сборке мы измерили эти запросы заново. Следующие 12 используют те же шесть преобразований с новыми данными. Указано время всех ответов, включая ошибки. Эти задания не входят в 85 выше.

Для Qwen3.8 Flash Next Q2 при последней доработке оба первых набора уже были известны. Во втором обнаружили пропуск строки. Только третий набор выбрали после сборки. В последнем столбце показано изменение на последних 12 парах каждой модели.

| Модель | Данные | Совпало | Верно | A → B, с | Изменение времени | Сначала A | Сначала B |
|:--|:--|--:|--:|--:|--:|--:|--:|
| [Qwen4 35B A3B](independent/a3b.json) | Повтор | 12/12 | 11/12 | 42,36 → 33,32 | -21,33% | -22,86% | -19,83% |
| [Qwen4 35B A3B](independent/a3b.json) | Новые | 12/12 | 11/12 | 43,58 → 33,60 | -22,90% | -23,40% | -22,42% |
| [DeepSeek V4.1 Flash](independent/deepseek.json) | Повтор | 12/12 | 12/12 | 111,40 → 103,08 | -7,47% | -8,17% | -6,81% |
| [DeepSeek V4.1 Flash](independent/deepseek.json) | Новые | 12/12 | 12/12 | 112,65 → 102,99 | -8,57% | -7,26% | -9,75% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | Повтор | 12/12 | 9/12 | 67,16 → 58,40 | -13,04% | -14,86% | -11,22% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | Повтор 2 | 12/12 | 10/12 | 66,34 → 57,94 | -12,66% | -14,04% | -11,28% |
| [Qwen3.8 Flash Next Q2](independent/flash-q2.json) | Новые | 12/12 | 9/12 | 67,55 → 57,80 | -14,44% | -15,91% | -12,91% |
| [GLM-5.3 Flash](independent/glm.json) | Повтор | 12/12 | 12/12 | 170,33 → 140,71 | -17,39% | -17,05% | -17,73% |
| [GLM-5.3 Flash](independent/glm.json) | Новые | 12/12 | 12/12 | 169,73 → 136,77 | -19,42% | -20,41% | -18,42% |
| [Muse Glimmer 1.5 30B](independent/muse.json) | Повтор | 12/12 | 11/12 | 49,31 → 47,71 | -3,26% | -2,61% | -3,91% |
| [Muse Glimmer 1.5 30B](independent/muse.json) | Новые | 12/12 | 10/12 | 49,56 → 47,17 | -4,82% | -5,51% | -4,11% |
| [Qwen3.8 Flash Next Q4](independent/flash-q4.json) | Повтор | 12/12 | 9/12 | 76,28 → 57,27 | -24,92% | -25,57% | -24,27% |
| [Qwen3.8 Flash Next Q4](independent/flash-q4.json) | Новые | 12/12 | 10/12 | 74,92 → 57,52 | -23,23% | -24,93% | -21,53% |

### Результаты по видам правок

| Модель | Задание | Верно | A → B, с | Изменение времени | Только новые данные |
|:--|:--|--:|--:|--:|--:|
| Qwen4 35B A3B | C# | 4/4 | 14,38 → 10,39 | -27,74% | -28,20% |
| Qwen4 35B A3B | Rust | 4/4 | 15,74 → 10,62 | -32,53% | -32,50% |
| Qwen4 35B A3B | Единицы измерения | 2/4 | 18,07 → 18,33 | +1,43% | +1,19% |
| Qwen4 35B A3B | C++ до комментария | 4/4 | 11,23 → 8,66 | -22,89% | -24,78% |
| Qwen4 35B A3B | Поле в кавычках | 4/4 | 12,67 → 8,61 | -32,07% | -32,85% |
| Qwen4 35B A3B | Пути nginx | 4/4 | 13,84 → 10,31 | -25,50% | -27,07% |
| DeepSeek V4.1 Flash | C# | 4/4 | 43,62 → 36,93 | -15,33% | -17,49% |
| DeepSeek V4.1 Flash | Rust | 4/4 | 32,66 → 32,11 | -1,70% | -2,01% |
| DeepSeek V4.1 Flash | Единицы измерения | 4/4 | 61,62 → 61,06 | -0,91% | -0,68% |
| DeepSeek V4.1 Flash | C++ до комментария | 4/4 | 22,64 → 22,51 | -0,58% | -0,37% |
| DeepSeek V4.1 Flash | Поле в кавычках | 4/4 | 25,57 → 24,40 | -4,59% | -8,23% |
| DeepSeek V4.1 Flash | Пути nginx | 4/4 | 37,93 → 29,06 | -23,39% | -22,55% |
| Qwen3.8 Flash Next Q2 | C# | 6/6 | 34,20 → 27,26 | -20,29% | -25,90% |
| Qwen3.8 Flash Next Q2 | Rust | 6/6 | 36,53 → 33,89 | -7,22% | -10,44% |
| Qwen3.8 Flash Next Q2 | Единицы измерения | 0/6 | 43,15 → 42,79 | -0,83% | -0,53% |
| Qwen3.8 Flash Next Q2 | C++ до комментария | 6/6 | 26,35 → 22,30 | -15,34% | -13,87% |
| Qwen3.8 Flash Next Q2 | Поле в кавычках | 4/6 | 28,78 → 21,84 | -24,11% | -22,74% |
| Qwen3.8 Flash Next Q2 | Пути nginx | 6/6 | 32,06 → 26,06 | -18,70% | -18,89% |
| GLM-5.3 Flash | C# | 4/4 | 58,30 → 49,95 | -14,31% | -17,95% |
| GLM-5.3 Flash | Rust | 4/4 | 56,21 → 44,15 | -21,45% | -23,59% |
| GLM-5.3 Flash | Единицы измерения | 4/4 | 78,24 → 77,41 | -1,07% | -1,16% |
| GLM-5.3 Flash | C++ до комментария | 4/4 | 45,17 → 34,73 | -23,10% | -23,18% |
| GLM-5.3 Flash | Поле в кавычках | 4/4 | 39,19 → 31,95 | -18,47% | -21,07% |
| GLM-5.3 Flash | Пути nginx | 4/4 | 62,94 → 39,28 | -37,60% | -35,97% |
| Muse Glimmer 1.5 30B | C# | 4/4 | 17,02 → 17,12 | +0,62% | -3,06% |
| Muse Glimmer 1.5 30B | Rust | 4/4 | 17,73 → 16,58 | -6,49% | -6,98% |
| Muse Glimmer 1.5 30B | Единицы измерения | 1/4 | 22,37 → 22,00 | -1,69% | -3,36% |
| Muse Glimmer 1.5 30B | C++ до комментария | 4/4 | 14,08 → 13,51 | -4,09% | -3,45% |
| Muse Glimmer 1.5 30B | Поле в кавычках | 4/4 | 12,96 → 11,73 | -9,51% | -9,95% |
| Muse Glimmer 1.5 30B | Пути nginx | 4/4 | 14,71 → 13,95 | -5,17% | -3,25% |
| Qwen3.8 Flash Next Q4 | C# | 4/4 | 25,89 → 17,93 | -30,73% | -26,18% |
| Qwen3.8 Flash Next Q4 | Rust | 4/4 | 27,58 → 18,37 | -33,40% | -32,87% |
| Qwen3.8 Flash Next Q4 | Единицы измерения | 0/4 | 32,75 → 31,66 | -3,31% | -3,66% |
| Qwen3.8 Flash Next Q4 | C++ до комментария | 4/4 | 19,36 → 14,71 | -24,01% | -24,77% |
| Qwen3.8 Flash Next Q4 | Поле в кавычках | 3/4 | 22,72 → 14,54 | -36,03% | -33,44% |
| Qwen3.8 Flash Next Q4 | Пути nginx | 4/4 | 22,89 → 17,57 | -23,24% | -24,91% |

Для [дополнительных заданий](additional.hpp) укажите те же модель, семейство и порт, что в инструкции ниже. Для каждой команды заново запустите процессы на обеих станциях. Первую и третью команды выполните на A, затем на B. Вторую и четвёртую выполните в обратном порядке. Последние две команды нужны только для третьего набора. Пятую выполните сначала на A, затем на B, а шестую в обратном порядке.

~~~bash
native/build/edit-probe "$PORT" "$model" "$family" 43613 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 70381 warm held_mounts held_export held_scope held_units held_rust held_routing
native/build/edit-probe "$PORT" "$model" "$family" 91349 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 85943 warm held_mounts held_export held_scope held_units held_rust held_routing
native/build/edit-probe "$PORT" "$model" "$family" 26749 warm held_routing held_rust held_units held_scope held_export held_mounts
native/build/edit-probe "$PORT" "$model" "$family" 57419 warm held_mounts held_export held_scope held_units held_rust held_routing
~~~

## Как повторить сравнение

Соберите [утилиты](../../docs/BUILD.md) и выполните локальные проверки из корня репозитория. Для каждой сборки выберите новые каталоги исходников и двоичных файлов. Выполните сборку на каждой Linux-станции. Выберите один и тот же профиль на обеих станциях. A включает изменения до патча edit-cursor, B включает и сам патч. Обе команды исключают более поздние изменения.

~~~bash
cmake --build native/build --target prepare launch draft-probe edit-probe check_edit_cursor check_cursor_examples check_observations pages
native/build/check_edit_cursor
native/build/check_cursor_examples
native/build/check_observations
native/build/edit-probe --check
native/build/edit-probe --check-requests
native/build/pages --check
~~~

Перед каждой строкой с запросами заново запустите процессы на обеих станциях. Для первой и третьей строк начните с A, затем повторите на B. Для второй и четвёртой начните с B, затем повторите на A. В `PORT` укажите порт координатора. Прогрев каждого запуска исключите. На сборку приходятся две серии по 11 правок и контрольных запросов и ещё 35 + 28 обычных запросов. На график для 56 задач попадают первые 28 запросов из каждой обычной серии.

<details>
<summary>Как собрать две версии · Qwen4 35B A3B</summary>

~~~bash
set -eu
profile=qwen4-gufo-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Инструкция по запуску](../../models/qwen4-35b-a3b/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `qwen4-gufo-pair`. При смене имени меняется хеш запроса.

~~~bash
model=qwen4-35b-a3b
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 4681 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 7679 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Как собрать две версии · DeepSeek V4.1 Flash</summary>

~~~bash
set -eu
profile=deepseek41-q2-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Инструкция по запуску](../../models/deepseek-v41-flash/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `deepseek41-q2-pair`. При смене имени меняется хеш запроса.

~~~bash
model=deepseek-v41-flash
family=deepseek
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 2659 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5827 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Как собрать две версии · Qwen3.8 Flash Next Q2</summary>

~~~bash
set -eu
profile=qwen-fast-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Инструкция по запуску](../../models/qwen38-flash-next-q2/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `qwen-fast-pair`. При смене имени меняется хеш запроса.

~~~bash
model=qwen38-flash-next-q2
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3943 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 8669 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Как собрать две версии · GLM-5.3 Flash</summary>

~~~bash
set -eu
profile=glm-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo
    bash tools/build.sh laguna
done
~~~

[Инструкция по запуску](../../models/glm53-flash/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `glm-pair`. При смене имени меняется хеш запроса.

~~~bash
model=glm53-flash
family=glm
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3767 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 5947 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Как собрать две версии · Muse Glimmer 1.5 30B</summary>

~~~bash
set -eu
profile=glimmer-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Инструкция по запуску](../../models/muse-glimmer-15-30b/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `glimmer-pair`. При смене имени меняется хеш запроса.

~~~bash
model=muse-glimmer-15-30b
family=muse
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 4679 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 7297 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<details>
<summary>Как собрать две версии · Qwen3.8 Flash Next Q4</summary>

~~~bash
set -eu
profile=qwen-quality-pair
for v in A B; do
    export SRC_DIR="$PWD/work/$profile-cursor-$v"
    export BUILD_DIR="$PWD/build/$profile-cursor-$v"
    if [ "$v" = A ]; then
        native/build/prepare --profile "$profile" --before edit-cursor --out "$SRC_DIR"
    else
        native/build/prepare --profile "$profile" --through edit-cursor --out "$SRC_DIR"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

[Инструкция по запуску](../../models/qwen38-flash-next-q4/). Выберите одни и те же веса и параметры на обеих станциях. На обеих укажите каталог соответствующей сборки. В примере имя модели взято из публичных настроек запуска. В замерах использовалось имя `qwen-quality-pair`. При смене имени меняется хеш запроса.

~~~bash
model=qwen38-flash-next-q4
family=qwen
BIN=native/build
"$BIN/edit-probe" "$PORT" "$model" "$family" 3481 warm sync_swift sync_python sync_routes sync_query sync_labels sync_events flagged tools exclude en_sky ts_queue
"$BIN/edit-probe" "$PORT" "$model" "$family" 7883 warm ts_queue en_sky exclude tools flagged sync_events sync_labels sync_query sync_routes sync_python sync_swift
"$BIN/draft-probe" "$PORT" "$model" "$family" 3943 $(cat experiments/block-schedule/broad.txt)
"$BIN/draft-probe" "$PORT" "$model" "$family" 8669 $(cat experiments/verified-drafts/mirror.txt)
~~~

</details>

<!-- cursor-api -->
### Повторная проверка API

На каждой модели сначала запустили прежнюю сборку, затем установленную. Совпали все ответы, включая ошибочные. Для скорости использовали по 320 токенов на ответ после прогрева при нулевой температуре. Время дано за все ответы серии замера скорости. Отдельно проверили 4 простых запроса и 48 заданий. Такой порядок измерения не исключает влияния дрейфа скорости во времени.

| Модель | Ответы | Медиана, ток/с | Первый токен, мс | Всего, с | Быстрый тест | Задачи | Ранее |
|:--|--:|--:|--:|--:|--:|--:|:--|
| [DeepSeek V4.1 Flash](../verified-drafts/api/deepseek-v41-flash.json) | 20 | 43,120 → 42,681 | 248,428 → 250,305 | 143,260 → 144,157 | 3/4 | 39/48 | [JSON](previous/deepseek-v41-flash.json) |
| [Muse Glimmer 1.5 30B](../verified-drafts/api/muse-glimmer-15-30b.json) | 10 | 43,963 → 43,811 | 394,071 → 396,489 | 76,315 → 76,366 | 3/4 | 35/48 | [JSON](previous/muse-glimmer-15-30b.json) |
| [GLM-5.3 Flash](../verified-drafts/api/glm53-flash.json) | 20 | 35,511 → 35,643 | 635,767 → 646,842 | 192,457 → 192,886 | 2/4 | 32/48 | [JSON](previous/glm53-flash.json) |
| [Qwen4 35B A3B](../verified-drafts/api/qwen4-35b-a3b.json) | 20 | 124,252 → 123,835 | 67,258 → 67,259 | 49,688 → 50,145 | 3/4 | 27/48 | [JSON](previous/qwen4-35b-a3b.json) |
| [Qwen3.8 Flash Next Q4](../verified-drafts/api/qwen38-flash-next-q4.json) | 20 | 77,098 → 76,981 | 175,979 → 175,813 | 82,836 → 82,858 | 3/4 | 38/48 | [JSON](previous/qwen38-flash-next-q4.json) |
| [Qwen3.8 Flash Next Q2](../verified-drafts/api/qwen38-flash-next-q2.json) | 20 | 92,782 → 93,044 | 181,090 → 181,403 | 71,974 → 71,257 | 3/4 | 35/48 | [JSON](previous/qwen38-flash-next-q2.json) |
<!-- /cursor-api -->
