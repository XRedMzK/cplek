# C Плек (C |)

[English](README.md) · [Примеры](examples/) · [Диагностика](docs/diagnostics/README.md) · [Участие в проекте](CONTRIBUTING.md)

C Плек — язык для программ, которые пишет ИИ и проверяет человек. Единственный [компилятор](bootstrap/plekc.plek) написан на самом C| и напрямую создаёт исполняемые файлы ELF для Linux x86-64. По умолчанию они статические.

## Быстрый старт

Для сборки нужны GNU Make и обычные утилиты Linux. [Проверенный начальный компилятор](bootstrap/seed/README.md) уже в репозитории. Сборка работает без сети, внешнего компилятора, ассемблера или линковщика.

```sh
set -e
make
./plekc run examples/main.plek
make test
```

[Программа](examples/main.plek) выведет `42`. Чтобы сохранить исполняемый файл, выполните `./plekc build examples/main.plek -o build/answer`, затем запустите `./build/answer`. Команда `./plekc --help` показывает параметры, `./plekc --version` выводит версию.

Потоковый интерфейс принимает исходник в UTF-8 через stdin и пишет ELF в stdout. Направляйте результат в новый файл. При ошибке компилятор возвращает код 1 и сообщает её позицию в stderr.

Для проверки исходника без записи ELF есть команда `check`. В этом примере ошибка намеренная. Компилятор вернёт код 1 и выведет JSON в stderr.

```sh
./plekc check examples/overflow.plek --format=json --diagnostics=D2
```

В отчёте D2 видны места объявления обеих переменных, тип `u8`, операнды `[250, 10]`, сумма `260` и верхняя граница `255`.

## Возможности

- [Целые числа](docs/integers.md) со знаком и без знака шириной 8, 16, 32 и 64 бита, `bool`, `char`, `str`. Для чисел есть [двоичная и шестнадцатеричная запись](examples/literals.plek). Компилятор проверяет арифметику, преобразования и индексы.
- [Побитовые операции](docs/integers.md#bitwise-operations) сохраняют ширину типа. Пример `./plekc run examples/bits.plek` упаковывает цвет и меняет флаги. При ошибке сдвига E0213 в D2 видны счётчик и допустимый диапазон.
- Локальные массивы, срезы с длиной и явное разрешение на изменение через `mut`. В [примере сортировки](examples/views.plek) изменяется только указанный диапазон.
- Циклы `for`, `while`, переходы `break`, `continue`, логические операторы с сокращённым вычислением.
- [Модули](docs/modules.md) подключают функции, записи, перечисления, объединения и глобальные переменные из соседних файлов. Запуск примера из трёх файлов — `./plekc run examples/modules/main.plek`.
- [Атомарные операции](docs/atomics.md) поддерживают проверяемую арифметику, сравнение с обменом и явный порядок памяти. Пример `./plekc run examples/atomics.plek`.
- Команда `./plekc run examples/workers.plek` запускает [четыре дочерних процесса](docs/atomics.md#concurrent-workers). Они обновляют два общих счётчика и передают результаты через флаги с порядком `release` и `acquire`.
- [`volatile`](docs/memory.md#volatile-access) сохраняет порядок, количество и ширину обращений к памяти. См. [пример](examples/volatile.plek).
- [Типизированные указатели](docs/memory.md) сохраняют границы доступной памяти. Пример `./plekc run examples/pointers.plek` меняет местами переменную и элемент массива.
- [Динамическая память](docs/memory.md#owning-a-heap-buffer) освобождается при выходе из области видимости или явно через `free`. В [примере с вводом](examples/grow.plek) буфер растёт по мере поступления данных.
- Цикл [`do`/`while`](examples/do-while.plek) выполняет тело хотя бы один раз. `continue` переводит управление к условию, `break` сразу завершает цикл.
- [`switch`](examples/switch.plek) проверяет полноту веток для перечислений, `bool` и целых чисел. В D1 и D2 компилятор перечисляет пропущенные варианты.
- [Числа с плавающей точкой](docs/floats.md) `fp32` и `fp64` поддерживают десятичные литералы, квадратный корень, проверяемые преобразования и [просмотр битов](examples/fp-bits.plek). Десятичный вывод `print` позволяет точно восстановить конечное число.
- [Веса bfloat16](docs/bfloat16.md) занимают по два байта. Умножение и накопление суммы идут в `fp32`. Запустите `./plekc run examples/bfloat16.plek` или `make test-bfloat16`.
- Запустите `./plekc run examples/neuron.plek` или [пример полносвязного слоя](examples/dense.plek). [Модуль векторов](docs/floats.md#vector-operations) проверяет размеры до записи в выходной буфер.
- [Перечисления](docs/enums.md) задают именованные варианты с проверяемыми кодами `i32`. Запустите `./plekc run examples/enums.plek` или посмотрите коды через `./plekc api examples/enums.plek`.
- [Объединения с меткой](docs/unions.md) хранят один активный вариант. Его данные доступны в соответствующей ветке `switch`. Запуск примера — `./plekc run examples/unions.plek`.
- [Типизированный результат](docs/results.md) `T or E` требует разобрать `Ok` и `Err` или вернуть обе возможности вызывающему коду. Пример деления с обработкой ошибок — `./plekc run examples/results.plek`.
- [Записи и массивы записей](docs/reviewable-code.md#records-by-value) поддерживают [вложенные записи и объединения с тегом](examples/nested.plek). Функции принимают и возвращают записи по значению. Для размещения полей по правилам System V есть [`repr(C)`](docs/layout.md). Команда `./plekc api examples/layout.plek --format=json` показывает смещения полей. Для записей, полей и переменных доступно [явное выравнивание](docs/layout.md#explicit-alignment). Пример можно запустить командой `./plekc run examples/alignment.plek`.
- [Указатели на функции](docs/functions.md) можно хранить в записях, передавать и возвращать. В примере `./plekc run examples/functions.plek` функция из записи обрабатывает срез.
- [Библиотека сортировок](docs/sort.md) включает восемь алгоритмов для `mut view i32`. Попробуйте `printf '8\n-3\n2\n' | ./plekc run tools/number-sort.plek`.
- [Внешние функции](docs/ffi.md) объявляются через `extern` и вызываются в `unsafe`. На системе с glibc попробуйте [вещественную математику](examples/ffi-math.plek), [возврат записи](examples/ffi-records.plek) или `./plekc run examples/ffi-sort.plek` для сортировки через `qsort` с компаратором на C|. Сам компилятор остаётся статическим.
- [Ввод с обработкой ошибок](docs/input.md) возвращает `i32 or ParseError`. Попробуйте `printf '1\nbad\n42\n' | ./plekc run examples/checked-input.plek`. После ошибочной строки программа прочитает число 42.
- [Библиотека для работы с текстом](docs/text.md) читает строки, собирает текст и разбирает целые числа. Попробуйте `printf '42\n' | ./plekc run examples/input.plek`.
- Пакеты [для работы с байтовыми строками](packages/text/) и [коллекциями](packages/collections/) подключаются через обычные импорты. Их примеры и контракты проверяет `make test-packages`.
- [Битовые поля](docs/layout.md#bit-fields) задаются через `bits(N)`, а начальная позиция — через `at(P)`. Ошибка E0217 защищает от потери старших битов при записи. Посмотреть раскладку можно командой `./plekc api examples/bit-layout.plek --format=json`.
- [Упаковка битовых полей](docs/layout.md#converting-a-record-to-an-unsigned-word) в целое без знака и обратное преобразование доступны через `pack_bits` и `unpack_bits`. Пример — `./plekc run examples/packed-word.plek`.
- [Массивы](docs/reviewable-code.md#initializing-arrays) можно заполнить одним значением `let a: i32[3] = 7` или полным списком `let a: i32[3] = {10, 12, 20}`. Выражения вычисляются слева направо. См. [пример весов нейронной сети](examples/dense.plek).
- [Буферы UTF-8 для внешних вызовов](docs/ffi.md#nul-terminated-utf-8) проверяют размер и отсутствие нулей внутри строки до начала записи. Пример для glibc можно запустить командой `./plekc run examples/cstr.plek`, нативные тесты — `make test-cstr`.
- [Форматирование](docs/format.md) проверяет шаблон и все аргументы до записи в буфер. Пример можно запустить командой `./plekc run examples/format.plek`, а тесты — `make test-format`.
- [Вариативные вызовы System V](docs/ffi.md#variadic-imports) учитывают типы аргументов в каждом месте вызова. Пример с glibc можно запустить командой `./plekc run examples/ffi-variadic.plek`.
- [Функции с переменным числом аргументов](docs/variadic.md) принимают отдельные значения или срез. Пример можно запустить командой `./plekc run examples/variadic.plek`.
- [SIMD для скалярного произведения](docs/optimization.ru.md#скалярное-произведение) вычисляет параллельно четыре произведения `fp32` или два `fp64` и сохраняет порядок сложения. Запустите `make test-vector` для сравнения со скалярной реализацией и `./plekc run tools/vector-bench.plek` для замеров.
- [Отчёт об оптимизациях](docs/optimization.ru.md#проверка-реализации) показывает исходное выражение, обоснование и байты машинного кода. Запустите `./plekc explain examples/divide-by-eight.plek --format=json`.
- [Снимки API](docs/api.md) показывают публичные сигнатуры и контракты. Команда `./plekc api lib/text.plek --format=json` выводит JSON. Команда `make check-api` сравнивает модули `text`, `decimal`, `input`, `sort`, `vector`, `bfloat16`, `format` и `cstr` с эталонами.
- [Контракты функций](docs/contracts.md) проверяют `requires` и `ensures`. В [отчёте D2](docs/contracts.md#inspect-the-evaluated-comparison) видны условие, место вызова или возврата и значения операндов последнего сравнения.
- [Статические проверки](docs/contracts.md#static-assertions) выполняются при компиляции. Пример проверки заголовка пакета можно запустить командой `./plekc run examples/static-assert.plek`.
- [Операции с файлами и процессами](docs/bootstrap.md#linux-file-and-process-operations) и [тесты на самом C|](tests/README.md).

Ряд возможностей старых версий ещё предстоит перенести. [Примеры для переноса](docs/proposals/) и [заметки о разработке](TODO.md) отделены от исполняемых примеров.

С v0.21.0 слово `static_assert` зарезервировано. [Приведения типов](docs/integers.md#expressions-inside-conversions) допускают выражения вида `u8(255 - i)` при `i: i32`. Ошибки контрактов выводятся на выбранном уровне JSON.

С v0.20.0 при копировании `lib/vector.plek` положите рядом `lib/bfloat16.plek`. Прежние сигнатуры векторных функций сохранены.

С v0.15.0 зарезервированы `fp32`, `fp64`, `fp_bits`, `fp32_from_bits`, `fp64_from_bits`, `sqrt`, `is_finite`, `is_infinite` и `is_nan`.

С v0.13.0 слова `union` и `is_variant` зарезервированы. При копировании `lib/text.plek` положите рядом `lib/decimal.plek`. Публичные сигнатуры прежнего модуля сохранены.

Начиная с v0.12.0 слова `enum`, `switch`, `case`, `default` и `do` зарезервированы. Если в вашем коде есть идентификаторы с этими именами, переименуйте их.

## Принципы

[Снаружи просто, внутри схема](docs/optimization.ru.md). Любое ускорение сохраняет гарантии языка и допускает проверку. [Стабильность наверху. Эволюция внизу](docs/stability.ru.md). Высокоуровневые интерфейсы меняются в последнюю очередь.

[Лицензия MIT](LICENSE)
