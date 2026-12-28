# Retired configurations

[Overview](README.md) · [Recipes](MODELS.md) · [Results](RESULTS.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md)

Both models stayed below 30 tok/s on the mixed workload. These results remain available for reproducing the earlier tests.

<!-- archive -->
| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/) | UD-IQ4_XS | 256K | — | **24.82** | — | 833 ms |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/) | UD-IQ3_S | 1,000,000 | — | **16.96** | — | 1,341 ms |

The 397B run at 260,842 input tokens delivered **11.94 tok/s**. Exact scores were 17/24 with direct answers and 24/24 with thinking. MiniMax used a different allowance.
<!-- /archive -->

## Qwen3.5 397B

Two builds on the **same pair** went from **22.37 to 24.82 tok/s (+10.95%)**. All 20 timed responses improved. The output digests and lengths matched for all 76 requests. [See the per-prompt comparison, source changes and the seven remaining standard-mode misses](models/qwen35-397b-a17b/#same-hardware-two-builds).

A separate [dense weight experiment](experiments/q397-dense/) changed 375 matrices. Pooled decode was **24.72 → 27.28 tok/s** with Q4_0. It was faster on 18/20 requests, with 0/20 identical outputs. Scores on the reasoning checks went from 24/24 to 22/24. The archive table reports the original weights.

The [router and draft comparison](experiments/q397-router/) tests BF16 router weights and a larger DFlash draft independently. With the original draft, BF16 gave **25.33 tok/s** pooled versus 24.72 for F32, with 24/24 reasoning checks passed. The router file preserves every weight value. Outputs matched on 2/20 timed prompts.

[397B DFlash graph reuse](experiments/dflash-graphs/) · We cut graph rebuilds from **773 to 95** across the same 1,251 decisions. The default fixed-length draft retains a higher median.

[397B dense kernels](experiments/q8-0/) · Unrolling two tiles cut time by 6.50% on a hot buffer. In a rotating bank of weights, that lead shrank to 0.60%.

[397B Vulkan experiments](experiments/iq3-s/) · Seven IQ3_S kernel variations passed the bitwise checks. The timing runs explain why the reference kernel stayed in use.

## MiniMax M3.1 Flash

The archive table uses the [latest DSpark repeat](models/minimax-m31-flash/) at **16.96 tok/s**. The first run below measured **16.82** with the same settings. The 20 timed responses matched across runs.[See which weights contribute to each step](models/minimax-m31-flash/#why-decode-is-still-expensive).

**DSpark won 19 of 20** on the same pair. Median speed went from **14.93 to 16.82 tok/s**. Combined APU energy went from **14.39 to 12.65 J/token**. Both configurations passed 10 of 24 strict questions at zero reasoning budget. [Compare each response and try either draft](models/minimax-m31-flash/#which-draft-to-use).

[**Switch off the draft and the result depends on the prompt.**](models/minimax-m31-flash/#does-drafting-actually-help) In a repeat against direct decoding, DSpark raised pooled speed from **16.28 to 20.75 tok/s** for code. On prose it fell from **16.24 to 15.69 tok/s**.

[![MiniMax M3.1 Flash. 10 to 24 exact answers on the same 24 prompts. Median first visible text moved from 1.53 to 2.78 seconds.](assets/minimax-budget.svg)](models/minimax-m31-flash/#reasoning-budget)

[MiniMax M3.1 Flash](models/minimax-m31-flash/#reasoning-budget) produced **16.82 tok/s** on 20 visible-only responses at zero reasoning budget. It missed all six code questions in a separate short test. A budget of 128 passed all six. [See the DSpark settings, source and trade-off](models/minimax-m31-flash/).

[MiniMax verification graphs](experiments/minimax-graphs/) · Reusing graphs raised pooled speed by **23.16%** at the same confidence cutoff. A fixed proposal limit of two still won the test.

## Engine changes

| Model | Source | Changes in the measured path |
| :-- | :-- | :-- |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/#what-changed) | [llama.cpp · Vulkan](engines/llama-qwen/engine.patch#L421) | Local expert reads, cached reductions, graph reuse and DFlash |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/#what-changed) | [llama.cpp · Vulkan](engines/llama-minimax/engine.patch#L32) | Sharded attention heads, Q4_0 K/V and DSpark with two proposals |

<details>
<summary>Кратко на русском</summary>

В архивной таблице указан [последний полный прогон MiniMax](models/minimax-m31-flash/) с DSpark. Медиана составила **16,96 ток/с**. В первом сравнении с теми же настройками получили **16,82**. Тексты 20 длинных ответов совпали. [Расчёт по файлам весов](models/minimax-m31-flash/#why-decode-is-still-expensive) показывает, почему четырёх выбранных экспертов недостаточно для оценки скорости.

[Для MiniMax сравнили два черновика](models/minimax-m31-flash/#which-draft-to-use) на тех же двух станциях. DSpark выиграл у DFlash2 в 19 из 20 запросов. Медиана выросла с **14,93 до 16,82 ток/с**. По датчикам обеих APU расход снизился с **14,39 до 12,65 Дж на токен**. В строке указан результат без рассуждения, при котором модель прошла 10 из 24 проверок.

[Когда помогает черновик MiniMax?](models/minimax-m31-flash/#does-drafting-actually-help) На восьми ответах с кодом DSpark поднял суммарную скорость с **16,28 до 20,75 ток/с**. На двенадцати текстах она снизилась с **16,24 до 15,69 ток/с**. Для сравнения повторили те же задания с отключённым черновиком.

### Сколько дали правки движка на 397B

На одной и той же паре станций медиана выросла с **22,37 до 24,82 ток/с (+10,95%)**. Все 20 ответов стали быстрее. Время до первого токена почти не изменилось, с 826 до 833 мс. У всех 76 запросов совпали число токенов и контрольная сумма ответа. Семь ошибок в обычном режиме тоже сохранились. [График по каждому заданию и разбор кода](models/qwen35-397b-a17b/#same-hardware-two-builds).

В [отдельном опыте с 375 матрицами](experiments/q397-dense/) скорость по общему времени генерации выросла с **24,72 до 27,28 ток/с** с Q4_0. Быстрее пришли 18 из 20 ответов. Текст изменился во всех 20 случаях. В режиме размышления получилось 22/24 при 24/24 у исходной версии. В архивной таблице указана сборка с исходными весами.

В [опыте с маршрутизацией и черновиком](experiments/q397-router/) отдельно проверили BF16 и более крупный DFlash. При исходном черновике скорость с BF16 составила **25,33 ток/с** по общему времени против 24,72 у F32. С размышлением пройдено 24 из 24 проверок. Веса перенесены точно, тексты совпали в 2 из 20 замеров.

[MiniMax M3.1 Flash](models/minimax-m31-flash/#reasoning-budget) без рассуждений выдаёт **16,82 ток/с** на 20 ответах длиной в 320 токенов. В отдельной проверке на 24 коротких задачах эта настройка дала 10 точных ответов. Бюджет в 128 токенов поднял результат до 24 из 24. Обе серии получили по 1 024 токена на ответ. В папке есть параметры DSpark, разбор изменений в механизме внимания и команды для повторения опыта.

- [Кэш графов MiniMax](experiments/minimax-graphs/) сократил число перестроений с 1 153 до 114. В режиме с порогом уверенности 0,45 суммарная скорость выросла на **23,16%**. Базовый режим с двумя предложениями всё ещё быстрее.
- [Сборка Strix HIP для MiniMax](engines/strix/) содержит исправление линковки, настройку транспорта и сравнение задержек TCP и RDMA.
- [Сохранение графов DFlash на 397B](experiments/dflash-graphs/) сократило число перестроек с 773 до 95 на 1 251 шаге. Обычная версия с фиксированной длиной черновика пока быстрее по медиане.
- [Плотные слои 397B](experiments/q8-0/) ускорились на 6,50% в тесте с повторным чтением одних данных. При чередовании буферов разница сократилась до 0,60%.

- [Семь вариантов Vulkan для 397B](experiments/iq3-s/) прошли побитовое сравнение. Для каждого есть патч и результаты измерений. Стабильного ускорения добиться не удалось.

</details>
