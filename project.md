# Weather CLI — Project Guide (Non-Technical)

A simple, friendly walk-through of the Weather CLI project.
Written in plain language so anyone can read it, understand it, and turn it into slides or a presentation.

---

## 1. What is this project? (The "Elevator Pitch")

The Weather CLI is a small computer program for Windows that shows you the current weather for any city you type in.

You open the program, type a city name (for example, "London" or "Karachi"), and click a button — or just press Enter. Within seconds, the program shows you:

- The city name
- The temperature
- What it "feels like" outside
- The humidity (how damp the air feels)
- The wind speed
- A short description of the weather (for example, "clear sky" or "light rain")

It looks like a normal Windows window with text, boxes, and buttons — nothing complicated.

---

## 2. Why was this built?

The goal was to create a simple, self-contained weather tool that:

- Runs on Windows without needing extra software installed
- Shows live weather from the internet
- Lets you change the city whenever you want without restarting
- Works even if you do not have an account with a weather service (a backup key is built in)

It is a learning project that shows how a small program can reach out to the internet, get weather information, and show it in a clean window.

---

## 3. How does it work? (Step by step)

Here is the journey of a single weather check, told as a story:

### Step 1: You open the program
You run the program and a window appears. It has a title, a small clock, a text box where you can type a city, a "Fetch Weather" button, and a "Quit" button.

### Step 2: You type a city
You type a city name into the text box. You can also leave it blank and type later.

### Step 3: You ask for the weather
You click "Fetch Weather" or press Enter. The program takes the city name you typed.

### Step 4: The program asks a weather service for information
Behind the scenes, the program sends a short request over the internet to a weather service (think of it as asking, "What is the weather in this city right now?").

It tries one weather service first. If that one does not answer, it tries a second one as a backup. This way, you still get an answer even if one service is having trouble.

### Step 5: The answer comes back
The weather service replies with information about the city: temperature, humidity, wind, and a description.

### Step 6: The window shows you the answer
The program takes that information and shows it in two side-by-side panels inside the window:
- Left panel: weather from the first service
- Right panel: weather from the backup service

You can compare them easily.

### Step 7: You can do it again
Type a new city, click "Fetch Weather," and the window updates with the new city's weather. No need to close and reopen the program.

### Step 8: You close the program
Click "Quit" and the window closes.

---

## 4. What do you see on the screen?

When the program is running, here is what appears, from top to bottom:

| Part of the window | What it shows |
|---|---|
| Title | "WEATHER CLI" |
| Clock | Today's date and the current time, updating every second |
| City box | A text box where you type a city name |
| Fetch button | Click it to get the weather for the city you typed |
| Quit button | Click it to close the program |
| Left panel | Weather details from the first weather service |
| Right panel | Weather details from the backup weather service |
| Status message | A short line at the bottom saying whether the fetch succeeded |

Inside each panel you will see:
- City name
- Temperature
- Feels-like temperature
- Humidity
- Wind speed
- Weather description

Each piece of information is shown in its own line with space between them, so nothing is crowded or hard to read.

---

## 5. How do you run it?

You do not need to install anything special to run the finished program.

1. Make sure you are on a Windows computer.
2. Open the folder where the program lives.
3. Run the small helper file called `run.cmd` (just double-click it, or type `.\run.cmd` in a terminal).
4. Optionally, type a city name after it, like `.\run.cmd "London"`. If you do not type a city, the window opens with an empty box for you to fill in.

The first time you run it, the program gets built automatically. After that, it starts right away.

---

## 6. What if I do not have a weather service key?

No problem. The program comes with a built-in backup key already inside it, so it works immediately without you signing up for anything.

If you want, you can also get your own free key from a weather service website and tell the program to use yours instead. The program will use your key if you provide one, otherwise it falls back to the built-in one.

---

## 7. What is inside the project? (A simple map)

The project is organized like this:

```
Weather CLI project
├── run.cmd          (double-click this to build and run the program)
├── run.ps1          (the same helper, for PowerShell users)
├── project.md       (this file — easy-to-read project guide)
└── project/
    ├── weather-cli/          (where the program is built)
    │   ├── main.c            (starts the program)
    │   ├── gui.c             (creates the window, buttons, and text)
    │   ├── weather.c         (asks the weather service and understands the answer)
    │   ├── http.c            (sends and receives information over the internet)
    │   ├── json.c            (reads the weather information that comes back)
    │   ├── utils.c           (formats the information nicely for the screen)
    │   ├── weather-cli.exe   (the finished program you run)
    │   └── deps/             (extra pieces the program needs, already included)
    ├── PLAN.md               (original plan and choices)
    └── PHASES.md             (day-by-day story of how it was built)
```

You do not need to look at any of the code files to use the program. They are there if you ever want to see how it was made.

---

## 8. Slide deck outline (if you want to present this)

Here is a ready-made outline you can use to create slides. Each item below is one slide.

| Slide | Title | What to say |
|---|---|---|
| 1 | Welcome | Introduce yourself and say you will show a simple Windows weather program. |
| 2 | What is it? | A program that shows live weather for any city, in a normal Windows window. |
| 3 | Why build it? | To learn how a small program can get live information from the internet and show it simply. |
| 4 | How it works — Step 1 | You open the window and see a text box, buttons, and a clock. |
| 5 | How it works — Step 2 | You type a city and click Fetch (or press Enter). |
| 6 | How it works — Step 3 | The program asks a weather service over the internet. |
| 7 | How it works — Step 4 | It tries a backup service if the first one does not answer. |
| 8 | How it works — Step 5 | The answer comes back with temperature, humidity, wind, and description. |
| 9 | What you see | Two side-by-side panels show the weather, clearly spaced and easy to read. |
| 10 | How to run it | Double-click `run.cmd`, optionally add a city name. |
| 11 | No setup needed | A built-in backup key means it works immediately. |
| 12 | Inside the project | Quick look at the file map (no code needed). |
| 13 | Thank you / Questions | Wrap up and invite questions. |

### Presentation tips
- Speak slowly and use simple words.
- Show the actual program running if you can — type a city and click Fetch live.
- Point out the two side-by-side panels and the clock at the top.
- Mention that it works offline-to-build (the pieces it needs are already included).

---

## 9. Frequently asked questions (simple answers)

**Q: Do I need to install anything to run it?**
A: No. Just run `run.cmd` on a Windows computer.

**Q: Do I need an internet connection?**
A: Yes, because it fetches live weather from the internet.

**Q: Do I need to sign up for a weather service?**
A: No. A built-in key is already included so it works right away.

**Q: Can I change the city without restarting?**
A: Yes. Just type a new city and click Fetch again.

**Q: What if one weather service does not work?**
A: The program automatically tries a second service as a backup.

**Q: Is this hard to understand?**
A: Not at all. This guide was written so anyone can read it without knowing programming.

---

## 10. Closing note

The Weather CLI is a small, friendly tool that brings live weather into a simple Windows window. It is easy to run, easy to use, and easy to explain. If you are presenting it, focus on what it does (show weather for any city) and how it looks (clean window, two panels, live clock) rather than how it was built.

---

*End of guide.*