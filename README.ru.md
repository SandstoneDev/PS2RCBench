# PS2RCBench

[English](README.md) · **Русский**

Бенчмарки на настоящей PSP: как работает статически перекомпилированная программа PlayStation 2. Сколько тактов процессора,
промахов кеша и ожидания памяти стоит каждое решение в генерации кода и в эмуляции системы (HLE). Весь код PS2 здесь синтетический.

| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Иконка&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; | Бенч | Что измеряет | Состояние |
|---|---|---|---|
| [<img src="docs/images/transbench_icon.png" width="144" height="80" alt="transbench">](transbench/README.md) | [transbench](transbench/README.md) | цену инструкции PS2 при разных способах генерации кода | измерен 2026-12-24, [результаты](results/transbench/2026-12-24/README.md) |
| [<img src="docs/images/icbench_icon.png" width="144" height="80" alt="icbench">](icbench/README.md) | [icbench](icbench/README.md) | размер и размещение кода: кеш инструкций | измерен 2026-12-24, [результаты](results/icbench/2026-12-24/README.md) |
| [<img src="docs/images/vubench_icon.png" width="144" height="80" alt="vubench">](vubench/README.md) | [vubench](vubench/README.md) | код VU0 / VU1: FPU, VFPU, интерпретатор; такты и точность | измерен 2026-12-24, [результаты](results/vubench/2026-12-24/README.md) |
| [<img src="docs/images/gmembench_icon.png" width="144" height="80" alt="gmembench">](gmembench/README.md) | [gmembench](gmembench/README.md) | память игры: окна адресов, scratchpad, раскладка данных, копирование, предвыборку | измерен 2026-12-24, [результаты](results/gmembench/2026-12-24/README.md) |
| [<img src="docs/images/gsgebench_icon.png" width="144" height="80" alt="gsgebench">](gsgebench/README.md) | [gsgebench](gsgebench/README.md) | текстуры, палитры и меши PS2 на GE; эффекты поверх кадра | измерен 2026-12-24, [результаты](results/gsgebench/2026-12-24/README.md) |
| [<img src="docs/images/sndbench_icon.png" width="144" height="80" alt="sndbench">](sndbench/README.md) | [sndbench](sndbench/README.md) | звук SPU2: декодер, голоса, размер порции, Media Engine | измерен 2026-12-24, [результаты](results/sndbench/2026-12-24/README.md) |
| [<img src="docs/images/meportbench_icon.png" width="144" height="80" alt="meportbench">](meportbench/README.md) | [meportbench](meportbench/README.md) | работу для Media Engine: задания, передачу, общие данные, оба процессора и GE одновременно | измерен 2026-12-24, [результаты](results/meportbench/2026-12-24/README.md) |
| [<img src="docs/images/pacebench_icon.png" width="144" height="80" alt="pacebench">](pacebench/README.md) | [pacebench](pacebench/README.md) | виртуальное время, ожидание, темп кадров, скорость игры, загрузку | измерен 2026-12-24, [результаты](results/pacebench/2026-12-24/README.md) |
| [<img src="docs/images/discportbench_icon.png" width="144" height="80" alt="discportbench">](discportbench/README.md) | [discportbench](discportbench/README.md) | диск PS2 на Memory Stick: файлы или образ, мелкие чтения, загрузку во время игры | измерен 2026-12-24, [результаты](results/discportbench/2026-12-24/README.md) |

**Результаты в виде правил для портов: [REPORT по-русски](docs/REPORT.ru.md), [in English](docs/REPORT.md).**

Те же правила в виде скилла для ИИ-агентов, только для PSP, на английском:
[ps2rc-psp-porting](skill/ps2rc-psp-porting/SKILL.md).

Как получены цифры: [METHOD по-русски](docs/METHOD.ru.md), [in English](docs/METHOD.md). Мелкие неожиданности по дороге:
[OBSERVATIONS по-русски](docs/OBSERVATIONS.ru.md), [in English](docs/OBSERVATIONS.md).

Не бенч: [ручки движка](docs/ENGINEKNOBS.ru.md), то есть сколько в одном настоящем порте стоят дальность прорисовки, детализация,
плотность, эффекты и звук.

На PSP не измерено: [replaybench](replaybench/README.md), порядок функций при сборке на записанной последовательности вызовов.
На вопрос ответила модель кеша на ПК, поэтому собранная программа на железе не запускалась.

## Запуск бенчей

`./build_release.sh <версия>` собирает архив из девяти измеренных программ в `dist/`. Программу, контрольная сумма которой
не та, что работала на консоли ([MEASURED.md5](results/MEASURED.md5)), скрипт не возьмёт. С `--build` он компилирует все девять из
исходников в отдельный архив `-src`. Эти файлы отличаются от измеренных: общий код в `common/` менялся после первых бенчей,
измеряемые функции нет.

1. Распакуйте архив в корень Memory Stick.
2. Поставьте в ARK частоту процессора 333 МГц. На другой частоте бенч остановится и ничего не измерит;
   PACEBENCH и DISCPORTBENCH продолжат, но напишут «NOT 333 MHz».
3. Запустите бенч из XMB. Не нажимайте HOME и не давайте PSP уснуть. Каждый идёт от нескольких секунд до двух минут.
4. Лог лежит текстовым файлом рядом с EBOOT.

- **Все бенчи, кроме PACEBENCH и DISCPORTBENCH, ненадолго входят в режим ядра через ARK**: ради счётчиков процессора или
  Media Engine.
- **SNDBENCH и MEPORTBENCH берут на себя Media Engine.** В конце GMEMBENCH, SNDBENCH и MEPORTBENCH, а также ICBENCH есть часть,
  которая на другой консоли может зависнуть; главный лог к этому времени уже записан. Если зависло, выключите PSP.
- **DISCPORTBENCH при первом запуске пишет 270 МБ** в свою папку `disc/`. Когда закончите, удалите её.
- Проверено на одной PSP-3008 с прошивкой 6.61 и ARK. На других моделях не запускалось.

Правила для каждой цифры: только настоящая PSP; процессор на 333 МГц, частота проверена циклом с замером времени в начале и в конце
прогона; порядок «контроль, тест, контроль»; шумные ячейки помечены. Эмулятор нужен только для проверки, что программа запускается.

Что где лежит: `common/` общий код (лог, проверка частоты, таймеры, окно счётчиков), по папке на каждый бенч,
`results/<бенч>/<дата>/` сырые логи, `docs/` отчёты. README и результаты отдельных бенчей на английском.

Лицензия: MIT, кроме частей из PS2RC (его звуковой движок и то, что пишет его транслятор), они под PS2RC License: см. [NOTICE](NOTICE).
Библиотеки в готовых программах: [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES.md).

Основано на PS2RC от SandstoneDev: https://github.com/SandstoneDev/PS2RC. Сообщество: https://discord.gg/wV8x46ZTDu

Кода игр, данных игр и прошивок здесь нет. Независимый проект, не связан с Sony Interactive Entertainment и издателями игр и не одобрен
ими; названия нужны только чтобы сказать, что измерялось.
