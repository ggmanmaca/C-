# 🚀 C+ (C-Plus) — Нативный 2D-движок и язык сценариев (v3.0)

**C+** — быстрый язык программирования на **C и SDL2**, объединяющий графику, логические вентили, циклы в стиле Lua и HTML-элементы (`index.h1`, `index.p`, `index.button`).

## 🛠️ Сборка и запуск на Linux
```bash
sudo apt update && sudo apt install build-essential libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev -y
git clone https://github.com/ggmanmaca/cplus.git
cd cplus
gcc cplus_engine.c -o cplus -lSDL2 -lSDL2_image -lSDL2_ttf
./cplus game.cplus
```

## 📖 Основные команды
* `let x = 10;` / `var x = 10;` / `let name = input("Имя: ");` — переменные и ввод
* `print("Привет, {name}")` / `console.log(...)` — вывод с подстановкой переменных
* `if x = 10;` / `while True;` / `for i = 1 to 5;` + отступ **`Tab`** — условия и циклы
* `wait(0.05);` / `random(1, 10)` / `KEY(t)` / `logic.AND(a, b)` — таймеры, случайные числа, клавиши и вентили
* `window(500, 400);` / `window.color("122,2,144");` / `window.draw.hero:hero(img.png)` — окно и спрайты
* `index.h1("Заголовок", x, y)` / `index.p("Текст", x, y)` / `index.button("id", "Кнопка", x, y, w, h)` / `index.click("id")` — HTML-интерфейс в окне
