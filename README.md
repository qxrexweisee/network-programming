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
| 0 | Синхронный TCP-чат | [hw0_sync_chat](my_homework/hw0_sync_chat/) |
| 1 | ООП-обёртка над TCP-сокетами | [hw1_oop](my_homework/hw1_oop/) |
| 2 | Сетевая игра «Камень, ножницы, бумага» | [hw2_rps](my_homework/hw2_rps/) |
| 3 | Система заявок в техническую поддержку | [hw3_support](my_homework/hw3_support/) |
| 4 | Многопользовательский TCP-чат | [hw4_chat](my_homework/hw4_chat/) |
| 5 | UDP-игра «Крестики-нолики» | [hw5_udp_tic_tac_toe](my_homework/hw5_udp_tic_tac_toe/) |
| 6 | TFTP — передача файлов по UDP | [hw6_tftp](my_homework/hw6_tftp/) |

## Структура репозитория

```text
network-programming/
├── README.md
└── my_homework/
    ├── CMakeLists.txt
    ├── README.md
    ├── hw0_sync_chat/
    ├── hw1_oop/
    ├── hw2_rps/
    ├── hw3_support/
    ├── hw4_chat/
    ├── hw5_udp_tic_tac_toe/
    └── hw6_tftp/
```

## Сборка всех заданий

Требуется CMake 3.16+ и компилятор C++17/C++20. Из корня репозитория:

```bash
cmake -S my_homework -B build
cmake --build build
```

В Windows с MinGW можно указать генератор:

```powershell
cmake -S my_homework -B build -G "MinGW Makefiles"
cmake --build build -j 4
```

## Запуск

Запускайте сервер и клиентские приложения в отдельных терминалах. Инструкции, порты и команды для каждой работы находятся в README соответствующей папки.

| Задание | Сервер | Клиент / проверка |
|---|---|---|
| 0 | `hw0_server` | два экземпляра `hw0_client` |
| 1 | `hw1_server` | `hw1_client` |
| 2 | `hw2_rps_server` | два экземпляра `hw2_rps_client` |
| 3 | `hw3_server` | `hw3_client` |
| 4 | режим `server-threaded` или `server-poll` | режим `client-threaded` или `client-poll` |
| 5 | `hw5_server` | два экземпляра `hw5_client` |
| 6 | `hw6_server` | TFTP-клиент или `test_wrq.py` |

Задания №0 и №1 используют TCP-порт 12345, поэтому их серверы запускаются по отдельности. Задание №5 использует UDP-порт 12350, задание №6 — UDP-порт 6969.

## Примечание

Решения в этом репозитории оформлены в отдельных каталогах. Для каждой работы приведены исходный код и инструкция по сборке/запуску. Задания №2 используют TCP-библиотеку из ДЗ №1.
