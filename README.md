# AutoEdit

AutoEdit — локальный корректор слов, набранных не в той раскладке. Пакет `layoutly`
содержит
интеграции для **Hyprland / Omarchy**, **GNOME** и **KDE Plasma**:

| Окружение | Интерфейс | Метод ввода |
| --- | --- | --- |
| Hyprland / Omarchy | Qt Quick с акцентным цветом Omarchy | Fcitx5 |
| GNOME | GTK4 | IBus |
| KDE Plasma | Qt Quick со стилем Plasma | Fcitx5 |

Раскладки берутся из системных настроек: Hyprland — через `hyprctl`, GNOME —
через GSettings, KDE Plasma — из `~/.config/kxkbrc`. AutoEdit не предполагает,
что у всех установлены русская и английская раскладки: выберите любую пару из
найденных XKB-вариантов. Ввод обрабатывается локально и не записывается;
пароли и чувствительные поля игнорируются.

## Словари и орфография

AutoEdit использует установленные Hunspell-словари для английского (US/UK),
русского, немецкого, испанского, французского, итальянского, нидерландского,
польского и греческого языков. В настройках можно выбрать пару словарей,
установить соответствующие Arch-пакеты или импортировать собственную пару
файлов `.dic` и `.aff`. Проверка и предложения доступны в редакторе AutoEdit: щёлкните слово правой
кнопкой, чтобы выбрать вариант или добавить слово в личный словарь;
в IME подсветка ограничена возможностями конкретного метода ввода.

Личные слова и исключения не отмечаются как ошибки. Автоисправление орфографии
можно включить отдельно. Горячая клавиша настраивается: по умолчанию она
переключает автоисправление, также можно назначить исправление слова перед
курсором (если приложение предоставляет surrounding text). Цвет и стиль
подчёркивания настраиваются для проверки в интерфейсе AutoEdit.

## Установка в Linux

Пакеты для Arch Linux, Debian/Ubuntu и Fedora доступны для x86_64 в
[GitHub Releases](https://github.com/antona7399/layoutly/releases/tag/v0.2.0).

**Arch Linux:**

```sh
sudo pacman -U https://github.com/antona7399/layoutly/releases/download/v0.2.0/layoutly-0.2.0-1-x86_64.pkg.tar.zst
```

**Debian 13 (trixie):**

```sh
curl -LO https://github.com/antona7399/layoutly/releases/download/v0.2.0/layoutly_0.2.0_amd64.deb
sudo apt install ./layoutly_0.2.0_amd64.deb
```

**Fedora:**

```sh
sudo dnf install https://github.com/antona7399/layoutly/releases/download/v0.2.0/layoutly-0.2.0-1.x86_64.rpm
```

### Сборка Arch-пакета из исходников

Чтобы собрать Arch-пакет вручную, установите инструменты сборки и выполните:

```sh
sudo pacman -S --needed base-devel cmake git gtk4 ibus fcitx5 \
  qt6-base qt6-declarative qqc2-desktop-style libxkbcommon
git clone https://github.com/antona7399/layoutly.git
cd layoutly
./bin/install
```

## Windows и macOS

Портативная версия для Windows и macOS исправляет выделенный текст по глобальной
горячей клавише. Она временно копирует выделение, вставляет исправление и
восстанавливает прежнее содержимое буфера обмена. Это пока не исправление
непосредственно при наборе; в этой версии распознаются английская и русская
раскладки.

Если комбинация занята, AutoEdit автоматически проверяет запасные варианты:
`Ctrl+Shift+Space`, `Ctrl+Alt+Space` и `Alt+Shift+Space`. Windows-архив
запускается после распаковки. Для macOS будет доступен универсальный DMG для
Intel и Apple Silicon. Сборка не подписана и не нотарифицирована, поэтому macOS
может потребовать открыть приложение через контекстное меню и выдать разрешение
Accessibility в настройках приватности.

Сборки Windows, macOS и Linux публикуются как отдельные assets в
[GitHub Releases](https://github.com/antona7399/layoutly/releases).

## Запуск и выбор окружения

Пункт **AutoEdit** автоматически определяет активное окружение. В меню также
будут отдельные пункты для ручного выбора GTK-интерфейса GNOME, Omarchy /
Hyprland или Plasma. То же можно сделать из терминала:

```sh
layoutly --auto
layoutly --gnome
layoutly --hyprland
layoutly --kde-plasma
```

Добавьте AutoEdit как метод ввода в IBus (GNOME) или Fcitx5 (KDE Plasma /
Hyprland), затем выберите пару раскладок и направление исправления в настройках.
Закройте окно — значок AutoEdit останется в панели; щелчок левой кнопкой мыши
снова откроет настройки. Для GNOME Shell отображение значка требует расширение
AppIndicator.

Включите фоновый запуск в настройках, чтобы AutoEdit запускался при входе и
выбирался активным методом ввода. В GNOME и KDE для этого используется XDG
Autostart, в Hyprland — пользовательские systemd-службы.

## Разработка

```sh
./bin/build
./bin/test
```

Лицензия MIT. См. [LICENSE](LICENSE).
