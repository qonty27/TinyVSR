# TinyVSR

[English](README.md) | **Русский**

[![Build](https://github.com/qonty27/TinyVSR/actions/workflows/release.yml/badge.svg?branch=main)](https://github.com/qonty27/TinyVSR/actions/workflows/release.yml) [![Release](https://img.shields.io/github/v/release/qonty27/TinyVSR)](https://github.com/qonty27/TinyVSR/releases/latest) [![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) [![Windows x64](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4)](../../releases)

Лёгкая нативная утилита на C++ (Win32) для переключения и настройки **NVIDIA RTX Video Super Resolution** из системного трея без открытия NVIDIA App.

Порт [Alex-D-Green/VsrSwitcher](https://github.com/Alex-D-Green/VsrSwitcher) с упором на минимальное потребление ресурсов, автономный EXE и нативный интерфейс Windows 10/11.

![Демонстрация TinyVSR](docs/demo.gif)

## Почему TinyVSR?

VsrSwitcher показал, что RTX VSR можно управлять без перезапуска видеоадаптера. TinyVSR сохраняет этот механизм и улучшает интеграцию с Windows:

- **Один портативный EXE** — не нужны .NET Runtime, VC++ Redistributable, дополнительные DLL или JSON-файлы рядом с программой.
- **Один постоянный значок в трее** — фиксированный GUID и `NIM_MODIFY` сохраняют идентичность значка при переключении ON/OFF. Закреплением рядом с часами управляет Windows.
- **Нативный интерфейс Windows 10/11** — системное контекстное меню, светлая и тёмная темы, высокая контрастность и DPI для каждого монитора.
- **Два языка (EN / RU)** — переключаются без перезапуска, по умолчанию используется язык интерфейса Windows.

## Требования

- **Windows 10 / 11 (x64)**
- **Видеокарта NVIDIA GeForce RTX** с поддержкой RTX Video Super Resolution
- Установленное **NVIDIA App** — TinyVSR использует его библиотеку `NvCpl.dll`.

Проверено на оборудовании RTX (Windows 11, NVIDIA App).

## Загрузка и использование

Скачайте нужную версию из раздела [Releases](../../releases/latest):

- **Установщик:** `TinyVSR-Setup-x64.exe` — установка для текущего пользователя без прав администратора, по умолчанию в `%LOCALAPPDATA%\Programs\TinyVSR`. Русский и английский языки установки, опциональные ярлыки в меню «Пуск» и на рабочем столе, автозапуск и добавление в PATH пользователя. Удаление через параметры Windows.
- **Портативная версия:** `TinyVSR-Portable-x64.exe` — переместите файл в постоянную папку перед включением автозапуска или закреплением значка, затем запустите.

Перед установкой, обновлением или удалением закройте любой запущенный экземпляр TinyVSR (включая портативную версию) через меню трея. При удалении настройки сохраняются, запись автозапуска удаляется только для установленного EXE, а из PATH удаляется только запись, добавленная установщиком.

> **Примечание:** релизы не подписаны Authenticode, поэтому Windows SmartScreen может запросить подтверждение. Сверьте контрольную сумму с `SHA256SUMS.txt`, изучите сборку GitHub Actions или соберите программу из исходников.

### Управление

- **ЛКМ** по значку или **`Ctrl+Alt+Shift+V`** — включение/выключение VSR с восстановлением последнего уровня качества.
- **ПКМ** — контекстное меню:
  - **Video Super Resolution** — быстрое переключение
  - **Качество** — `1 - Очень низкое`, `2 - Низкое`, `3 - Среднее`, `4 - Высокое` или `Авто`
  - **Приоритет ГП (только Авто)** — низкий, средний, высокий
  - **Показывать индикатор состояния на видео** — переключение индикатора VSR от NVIDIA
  - **Запускать вместе с Windows** — автозапуск текущего пользователя (HKCU)
  - **Горячая клавиша...** — настройка глобального сочетания через `RegisterHotKey`, без низкоуровневых хуков клавиатуры
  - **Настройки значков панели задач...** — параметры Windows
  - **Язык** — `English` / `Русский`
  - **О программе TinyVSR...** — версия, ссылка на проект и благодарности
  - **Выход** — завершение приложения

## Командная строка

Если при установке выбрать **Добавить TinyVSR в PATH**, откройте новый терминал и используйте `TinyVSR --doctor --json | Out-String` из любой папки.

Исполняемый файл также работает как CLI (`--json` возвращает один JSON-объект для команд с выводом). В PowerShell используйте конвейер для ожидания GUI-приложения:

```powershell
.\TinyVSR-Portable-x64.exe --status --json | Out-String
.\TinyVSR-Portable-x64.exe --doctor --json | Out-String
.\TinyVSR-Portable-x64.exe --toggle | Out-String
.\TinyVSR-Portable-x64.exe --quality high | Out-String
.\TinyVSR-Portable-x64.exe --indicator toggle | Out-String
Start-Process .\TinyVSR-Portable-x64.exe -ArgumentList '--exit' -Wait
```

Команды: `--status`, `--doctor`, `--toggle`, `--on [level]`, `--off`, `--quality <off|verylow|low|medium|high|auto|0..5>`, `--gpu-util <low|medium|high|0..2>`, `--indicator <on|off|toggle>`, `--exit`, `--help`, `--version`.

Регистр названий команд и перечисляемых значений не имеет значения. Для установленной версии используйте `TinyVSR.exe` вместо `TinyVSR-Portable-x64.exe` в этих командах.

## Принцип работы и конфиденциальность

- **TinyVSR не отправляет телеметрию и сам не выполняет сетевых запросов.** Ссылка на GitHub открывается в браузере; NVIDIA App и его DLL работают по собственным правилам.
- **Нет постоянной блокировки `NvCpl.dll`.** Вызовы API NVIDIA выполняются в краткоживущих процессах; основное приложение в трее не удерживает DLL.
- **Реестр драйвера только для чтения.** Трей читает `HKLM\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}\NNNN`, используя `RegNotifyChangeKeyValue` и резервную периодическую проверку.
- **Проверка безопасности перед записью.** TinyVSR проверяет, что недокументированный API отклоняет недопустимый ID `0xFFFF`, и сравнивает текущие значения API с реестром. Несовпадение блокирует запись; это не гарантирует совместимость со всеми будущими версиями NVIDIA App.
- **Настройки текущего пользователя:**
  - `HKCU\Software\TinyVSR` — `LastQuality`, `Hotkey`, `Language`
  - `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` — запись `TinyVSR` при включённом автозапуске
  - Состояние Windows `StartupApproved\Run` учитывается и сбрасывается при изменении автозапуска.

## Сборка из исходников

Необходимы Visual Studio 2022 (MSVC v143 x64, Windows SDK, CMake):

```bat
cmake --preset vs2022-x64
cmake --build --preset release
```

Результат: `build/Release/TinyVSR.exe`.

Для сборки установщика установите [Inno Setup 6.3 или новее](https://jrsoftware.org/isinfo.php) на компьютер для разработки и запустите из корня репозитория:

```powershell
powershell -ExecutionPolicy Bypass -File .\installer\build.ps1
```

Результат: `dist/TinyVSR-Setup-x64.exe`. Inno Setup нужен только при сборке. Версия установщика берётся из EXE, версия приложения задаётся в `CMakeLists.txt`.

[GitHub Actions](../../actions) собирает оба файла, выполняет базовые тесты и формирует `SHA256SUMS.txt`. Проверка загруженных файлов:

```powershell
Get-FileHash .\TinyVSR-Portable-x64.exe -Algorithm SHA256
Get-FileHash .\TinyVSR-Setup-x64.exe -Algorithm SHA256
```

## История изменений

См. [CHANGELOG.md](CHANGELOG.md).

## Благодарности и лицензия

Распространяется по [лицензии MIT](LICENSE).

Порт на нативный C++ оригинального проекта [**VsrSwitcher**](https://github.com/Alex-D-Green/VsrSwitcher) от **Alex-D-Green**. Большое спасибо за исследование и документирование точек входа `NvCpl.dll` NVIDIA App, порядка параметров и идентификаторов настроек (`0x317`, `0x32F`, `0x330`).
