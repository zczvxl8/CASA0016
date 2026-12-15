<h1 align="center">An Intelligent Hydration Companion</h1>

<p align="center">
  This Arduino-powered coaster uses changes in cup weight to estimate how much water you drink while you work or study.
</p>

<p align="center">
  <a href="https://youtu.be/8SxQ8O0nx5k"><strong>▶ Watch the demo on YouTube</strong></a>
  &nbsp;·&nbsp; <a href="#quick-start">Quick start</a>
  &nbsp;·&nbsp; <a href="#design">Design</a>
  &nbsp;·&nbsp; <a href="#hardware">Hardware</a>
  &nbsp;·&nbsp; <a href="#project-files">Project files</a>
</p>

<p align="center">
  <a href="images/fina_project.png">
    <img src="images/fina_project.png" alt="Smart coaster prototype" width="640">
  </a>
  <br>
  <a href="images/fina_project.png"><em>Smart coaster prototype</em></a>
</p>

## How it works

- **Personalised target.** The coaster uses your profile, session length, room temperature and humidity to suggest how much water to drink.
- **Intake tracking.** The coaster compares the cup’s weight before and after each drink. When it detects a large enough drop, it adds the estimated amount to your session total.
- **Progress and reminders.** An OLED progress bar shows how close you are to your target. Coloured LEDs and voice prompts remind you when it’s time to drink.

## Quick start

Turn the **left knob** to move through the menu and press it to confirm. Turn the **right knob** to adjust the volume.

1. **Choose a profile.** Use guest mode, select a saved profile or create a new one. To create a profile, weigh your empty cup and enter your age, sex, body weight and activity level. You can save up to four profiles.
2. **Start a session.** Fill your cup, place it on the coaster and choose a duration of **1–8 hours**. Confirm the suggested drinking target.
3. **Drink as usual.** Return the cup to the coaster after each drink so the coaster can update the progress bar.

When the session ends, the coaster starts a new one automatically if the cup is in place and its weight is stable.


<p align="center">
  <a href="images/user_diagram.png">
    <img src="images/user_diagram.png" alt="Diagram of how to use the smart coaster" width="800">
  </a>
  <br>
  <a href="images/user_diagram.png"><em>User interaction diagram</em></a>
</p>

### Status lights

| LED colour | What it means |
| :--- | :--- |
| 🔵 Blue | Monitoring water intake |
| 🟡 Yellow | First reminder to drink |
| 🟠 Orange | Second reminder to drink |
| 🟢 Green | Session target reached |

## Design

The weight sensor sits in the coaster, so you can use your own cup. The two knobs separate menu navigation from volume control, and voice reminders let you keep your eyes on your work.

<p align="center">
  <a href="images/sketch_design.jpg">
    <img src="images/sketch_design.jpg" alt="Concept sketch of the smart coaster" width="620">
  </a>
  <br>
  <a href="images/sketch_design.jpg"><em>Concept sketch</em></a>
  &nbsp;·&nbsp; <a href="cad/">Explore the CAD models</a>
</p>

## Hardware

The Arduino Uno R3 reads the sensors, estimates water intake and controls the display, lights and audio.

<p align="center">
  <a href="images/system_architecture.png">
    <img src="images/system_architecture.png" alt="Smart coaster system architecture showing the Arduino, sensors, controls and outputs" width="800">
  </a>
  <br>
  <a href="images/system_architecture.png"><em>System architecture</em></a>
</p>

| Function | Components |
| :--- | :--- |
| Session control and calculations | Arduino Uno R3 |
| Cup weight | Load cell and HX711 amplifier |
| Room temperature and humidity | DHT22 sensor |
| Menu navigation and volume | Rotary encoder and potentiometer |
| Progress and status | SH1106 OLED display and NeoPixel LEDs |
| Voice reminders | DFPlayer Mini and speaker |

[View the parts list and pin connections](hardware/BOM.md)

## Project files

| Folder | Contents |
| :--- | :--- |
| [`firmware/`](firmware/) | Arduino sketch |
| [`hardware/`](hardware/) | Components and wiring |
| [`cad/`](cad/) | CAD models and 3D printing files |
| [`audio/`](audio/) | Voice prompts |
| [`images/`](images/) | Prototype photo, concept sketch and diagrams |
| [`test/`](test/) | Test files |

## Research

The coaster adapts the water turnover model described by [Yamada et al. (2022)](https://doi.org/10.1126/science.abm8668) to suggest drinking targets and set reminder intervals.

This smart coaster is a design prototype. Its drinking targets have not been clinically validated and should not be used as medical advice.
