# Сетевое программирование

Репозиторий с домашними заданиями по дисциплине «Сетевое программирование».

| | |
|---|---|
| Автор | Александр Макин |
| Группа | 9/3-РПО-24/1 |
| Курс | 2026/2027 |
| Язык | C++ |
| Сборка | CMake |
| Платформы | Windows / Linux |

## Выполненные задания

| № | Задание | Решение |
|---|---|---|
| 1 | ООП-обёртка над TCP-сокетами | [hw1_oop](my_homework/hw1_oop/) |
| 2 | Сетевая игра «Камень, ножницы, бумага» | [hw2_rps](my_homework/hw2_rps/) |
| 3 | Система заявок в техническую поддержку | [hw3_support](my_homework/hw3_support/) |
| 4 | Многопользовательский TCP-чат | [hw4_chat](my_homework/hw4_chat/) |

## Структура

```text
network-programming/
├── README.md
└── my_homework/
    ├── CMakeLists.txt
    ├── README.md
    ├── hw1_oop/
    ├── hw2_rps/
    ├── hw3_support/
    └── hw4_chat/
        └── complete/
```

## Сборка

```bash
cmake -S my_homework -B build
cmake --build build
```

Подробные инструкции по каждому заданию находятся в соответствующих README.
