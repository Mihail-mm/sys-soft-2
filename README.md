# СПО · Лабораторная работа 2 · Вариант 2

Программа строит граф потока управления для каждого метода с телом и общий граф вызовов. Модуль [lang](src/lang) и [грамматика](grammar/parser.y) перенесены из ЛР1. Для сборки достаточно этой папки.

[Отчёт](report.md) · [CFG main](img/main.main.svg) · [Граф вызовов](img/callgraph.svg) · [Вложенные циклы](img/loops/example.main.svg)

## Запуск в CLion

Открыть папку проекта, выбрать профиль Debug и конфигурацию **lab2**, нажать Run. Аргументы сохранены в [.run/lab2.run.xml](.run/lab2.run.xml).

```text
-o out examples/program/main.txt examples/program/math.txt examples/program/util.txt
```

В каталоге `out` появятся четыре файла вида `имяФайла.метод.dot` и `callgraph.dot`. Для обновления SVG после запуска выполнить в терминале проекта `python render.py out`. Скрипт вызывает Graphviz для всех DOT в каталоге и подкаталогах. Готовые иллюстрации для отчёта хранятся отдельно в `img`.

## Сборка и тестирование

Нужны CMake 3.20+, компилятор C17 и генераторы Flex 2.6 и Bison 3.8. На Windows используется MinGW из CLion и генераторы Flex и Bison из Ubuntu в WSL. В Linux Flex и Bison должны быть доступны в PATH. Python и Graphviz нужны только для преобразования DOT в SVG.

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/lab2 -o out examples/program/main.txt examples/program/math.txt examples/program/util.txt
./build/lab2 -o out/loops examples/example.txt
./build/lab2 -o out/expr examples/expressions.txt
python render.py out
```

Без `-o` или `--output` CFG записывается рядом с соответствующим входным файлом. Граф вызовов сохраняется рядом с определением `main`. Если его нет, программа предупреждает и использует каталог первого файла.

Для демонстрации ошибок запустить `./build/lab2 examples/errors.txt`. При ошибках анализа программа возвращает код 1 и не записывает графы. Старые файлы в каталоге сохраняются.

## Деревья операций

В компактном CFG чтение x записывается как `GET(IDENT(x))`, а цель записи — как IDENT(x). Для развёрнутого CFG выполните из корня проекта

```powershell
./cmake-build-debug/lab2.exe --trees -o out/trees examples/program/main.txt examples/program/math.txt examples/program/util.txt
python render.py out/trees
Start-Process ./out/trees/math.gcd.svg
```

Рамка объединяет деревья одного базового блока. Пунктир показывает порядок выражений и условие IF. Цифры на сплошных рёбрах дерева задают порядок операндов. Для LOG_AND и LOG_OR подпись второго операнда указывает условие его вычисления.
