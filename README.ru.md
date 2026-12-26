[English](README.md) | **Русский**

# Calc32

Классический калькулятор в стиле Windows XP для Linux.

![Светлая тема](docs/light.ru.png)
![Тёмная тема](docs/dark.ru.png)

## Возможности

* Обычный и инженерный режимы, Hex / Oct / Bin, статистика, перевод величин
* Точность 32 знака: `0,1 + 0,2 - 0,3` - ровно 0, `1 / 3 * 3` - ровно 1. Числа почти до 10^10000
* Темы: светлая, тёмная и классическая (`Вид -> Тема`)
* Ввод с клавиатуры, выделение и копирование числа или его части
* Русский и английский интерфейс: как в системе или по выбору (`Вид -> Язык`)

## Установка

**Пакет** для Debian 12 / 13 и Ubuntu 24.04 (amd64), подходит для любого рабочего стола: скачайте `.deb` со страницы
[Releases](https://github.com/ksrp1984/calc32/releases) и выполните

    sudo apt install ./calc32_*_amd64.deb

Удалить: `sudo apt remove calc32`.

**Из исходников** в Debian или Ubuntu:

    sudo apt install cmake g++ qt6-base-dev
    cmake -S . -B build && cmake --build build -j
    sudo cmake --install build                       # для всех, в /usr/local

Только для себя, без sudo: `cmake --install build --prefix ~/.local`.
Попробовать без установки: `./build/calc32`. Подходит и Qt 5 (`qtbase5-dev`).

Удалить: `sudo cmake --build build --target uninstall` (папку `build` сохраните, по ней работает удаление).

## Отличия от калькулятора Windows XP

* `2 + 2 * 2 =` в обычном режиме даёт 6 (по приоритету операций). XP считал слева направо: 8.
* `200 * 10 % =` даёт 20. В XP после `%` тоже видно 20, но `=` умножает ещё раз: 4000.
* Кубический корень из отрицательного числа извлекается; XP выдаёт ошибку.

Остальное сверено с настоящим `calc.exe` из XP примерно на 3000 примеров: [сравнение](docs/xp-comparison.md) (на английском).

## Разработка

Устройство проекта, тесты и сверка с эталоном описаны в [docs/development.md](docs/development.md) (на английском).

## Происхождение

Calc32 начинался как порт калькулятора [ReactOS](https://reactos.org). От него остались логика кнопок, раскладка окна,
русские и английские тексты и таблицы перевода величин. Автор ReactOS Calc - Carlo Bramini.
[Найденные в нём ошибки](docs/reactos-bugs.md) здесь исправлены.

Вычисления выполняет [Ratpack](https://github.com/microsoft/calculator) - библиотека точной арифметики
из калькулятора Windows, открытая Microsoft.

Всё остальное - окно на Qt, темы, обёртку над Ratpack, тесты, значок и установку, а также сам перенос кода
ReactOS - написал Claude (ИИ-модель компании Anthropic) по просьбам и замечаниям владельца проекта,
который ставил задачи, проверял программу на своей системе и находил ошибки.

Проект не связан с Microsoft, ReactOS и Anthropic и не одобрен ими. Windows - товарный знак Microsoft.

## Лицензия

GNU LGPL 2.1 или новее, текст в [LICENSE](LICENSE).

* ReactOS Calc: © 2007-2017 Carlo Bramini, LGPL 2.1 или новее (по заголовкам файлов). Исходники из ReactOS, коммит
  `2f40c31e5e7cbee91ebfa69e0c4394455198c664`; лежавший рядом `copying.txt` (GPL 2) сохранён в `tests/reactos-engine/COPYING`.
* Ratpack: © Microsoft Corporation, [MIT](third_party/ratpack/LICENSE).
* Catch2 (только для тестов): © Catch2 Authors, [BSL-1.0](third_party/catch2/LICENSE.txt).
