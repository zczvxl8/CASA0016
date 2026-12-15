# HydraSense

HydraSense is an Arduino-based smart coaster designed to help people remember to drink while studying or working. It uses temperature, humidity and personal information to suggest a drinking target, and estimates water intake from changes in cup weight.

<p align="center">
  <img src="images/fina_project.png" alt="HydraSense prototype" width="560">
</p>

## Demo

[Watch the product demonstration](demo/README.md)

<!-- https://youtu.be/8SxQ8O0nx5k -->

## Main features

- Personalised drinking targets based on environmental conditions, user profile and session duration.
- Weight-based water intake tracking with an OLED progress bar.
- Colour-coded LED feedback and voice reminders.
- Up to four saved user profiles, plus a guest mode.
- Automatic session renewal when the cup is in place and stable.

## How it works

Use the left knob to navigate and confirm options, and the right knob to adjust the volume. New users weigh their empty cup, enter their age, sex, body weight and activity level, then choose whether to save their profile.

Place the filled cup on the coaster, select a session duration (1–8 hours) and confirm the suggested target. HydraSense records estimated water intake each time the cup is lifted and returned, provided a sufficient weight change is detected.

| LED colour | Status |
| --- | --- |
| Blue | Monitoring |
| Yellow | First drinking reminder |
| Orange | Second drinking reminder |
| Green | Drinking target reached |

For a quick demonstration, select **Timing: DEMO** in the session menu. Each session hour is represented by one minute.

## Hardware

Arduino Uno R3, DHT22, load cell with HX711, SH1106 OLED, rotary encoder, potentiometer, NeoPixel LEDs and DFPlayer Mini with a speaker.

See the [hardware list and pin connections](hardware/BOM.md) for the full list.

## Project files

| Folder | Contents |
| --- | --- |
| [firmware](firmware/) | Arduino sketch |
| [hardware](hardware/) | Components and wiring |
| [cad](cad/) | CAD models and 3D printing files |
| [audio](audio/) | Voice prompts |
| [documentation](documentation/) | Research, development, testing and user guide |
| [images](images/) | Design and prototype photos |
| [demo](demo/) | Product demonstration |

## Research

The hydration algorithm adapts the water turnover model from Yamada et al. (2022) to adjust suggested drinking targets and reminder intervals. HydraSense is a design prototype; its drinking targets are not medically validated recommendations.

[](references.md)
