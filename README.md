# Layoutly

![Layoutly settings window](docs/screenshot.png)

Лёгкий корректор русской и английской раскладки для Linux. Layoutly работает как системный метод ввода — **IBus в GNOME** и **Fcitx5 в KDE Plasma и Hyprland**. Для GNOME используется GTK-интерфейс, для KDE — Qt Quick с темой Plasma, для Omarchy/Hyprland — Qt Quick с акцентным цветом Omarchy.

При наборе слова Layoutly показывает его как предварительный ввод и исправляет при пробеле или знаке препинания. Например, `ghbdtn` превращается в `привет`. Проверка выполняется локально; ввод не записывается. Layoutly не обрабатывает пароли и чувствительные поля.

> **Ранняя версия:** встроен небольшой базовый словарь русских и английских слов. Исправление срабатывает, когда исходное слово не распознано, а его вариант в другой раскладке есть в словаре. Это пока не полноценная замена Punto Switcher для произвольных слов.

## Установка готового пакета в Arch Linux (x86_64)

Установите runtime-зависимости, скачайте пакет из GitHub Release и установите его через pacman:

```sh
sudo pacman -S --needed fcitx5 gtk4 ibus python-gobject \
  qt6-base qt6-declarative qqc2-desktop-style
curl -fL -o layoutly-0.1.2-1-x86_64.pkg.tar.zst \
  https://github.com/antona7399/layoutly/releases/download/v0.1.2/layoutly-0.1.2-1-x86_64.pkg.tar.zst
echo '58b99d147542bfffe243e93f1a90a786cf96898598a71f30be839a2b08d82023  layoutly-0.1.2-1-x86_64.pkg.tar.zst' | sha256sum -c
sudo pacman -U ./layoutly-0.1.2-1-x86_64.pkg.tar.zst
```

Для других архитектур соберите пакет из исходников, как описано ниже.

## Сборка Arch-пакета из исходников

Установите инструменты сборки и системные зависимости:

```sh
sudo pacman -S --needed base-devel cmake git gtk4 ibus fcitx5 \
  qt6-base qt6-declarative qqc2-desktop-style
```

Скачайте проект и соберите пакет:

```sh
git clone https://github.com/antona7399/layoutly.git
cd layoutly
./bin/install
```

`bin/install` собирает пакет и устанавливает его через `makepkg -fsi`. После установки запустите **Layoutly** из меню приложений.

Затем добавьте **Layoutly** как метод ввода:

- **GNOME:** Settings → Keyboard → Input Sources → Add Input Source → Layoutly. При необходимости перезапустите IBus или выйдите и войдите в систему.
- **KDE Plasma:** откройте Fcitx5 Configuration, добавьте Layoutly в список методов ввода.
- **Hyprland / Omarchy:** откройте Fcitx5 Configuration и добавьте Layoutly; если Fcitx5 ещё не настроен как метод ввода Wayland, выберите его в настройках ввода Omarchy.

Переключите активный метод ввода на Layoutly в приложении, где нужно исправлять текст. Само наличие обычных английской и русской раскладок не включает коррекцию — должен быть выбран Layoutly.

## Другие дистрибутивы

Готовый пакет сейчас предоставлен для Arch Linux. На других дистрибутивах установите соответствующие dev-пакеты CMake, C++17, Fcitx5 SDK, GTK 4, IBus с Python GObject introspection, Qt 6 Quick Controls и `pkg-config`, затем выполните:

```sh
./bin/build
sudo ./bin/install-manual
```

Для GNOME должен быть установлен и запущен IBus, для KDE Plasma и Hyprland — Fcitx5.

## Сборка из исходников

Требуются C++17, CMake, Fcitx5 SDK, Qt 6 Quick Controls, GTK 4 и `pkg-config`.

```sh
./bin/build
./bin/test
```

В `build/bin/` появятся отдельные интерфейсы GNOME и Qt. `bin/layoutly` выбирает нужный интерфейс по `XDG_CURRENT_DESKTOP`; установленный пакет добавляет этот запускатель в меню приложений.

Для разработки из исходников приложение Qt можно запустить так:

```sh
LD_LIBRARY_PATH="$PWD/build/fcitx" ./build/bin/layoutly-qt
```

## Что входит

- Общий C++-движок исправления раскладки.
- Адаптер Fcitx5 для KDE Plasma и Hyprland.
- IBus-адаптер для GNOME.
- Нативные настройки GTK4 и Qt Quick.
- Общий переключатель автоисправления в `~/.config/layoutly/settings.ini`.

## Лицензия

MIT. См. [LICENSE](LICENSE).
