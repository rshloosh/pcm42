# PCM42 Delay Plugin

A high-quality digital emulation of the classic Lexicon PCM42 digital delay unit as a VST3/AU plugin.

## Overview

The PCM42 Delay plugin faithfully reproduces the warm, musical sound of the original Lexicon PCM42 hardware, a legendary digital delay processor from the early 1980s. This plugin captures the distinctive character, saturation, and modulation capabilities that made the original unit a studio staple.

## Features

- Accurate emulation of the PCM42's delay line with extended range (5ms to 2000ms)
- Modeled input and output stages to capture the unit's distinctive character
- Feedback control with accurate modeling of the feedback path characteristics
- Rich modulation section with multiple LFO shapes:
  - Sine
  - Triangle
  - Square
  - Random
- Host tempo sync option
- High-pass and low-pass filters to shape the delay tone
- Input gain control for driving the saturation stage
- Faithful GUI inspired by the original hardware

## Requirements

- Compatible with all major DAWs that support VST3 or AU plugins
- macOS 10.11 or later
- Windows 8 or later

## Installation

### macOS
- Copy the `.component` file to `/Library/Audio/Plug-Ins/Components/` for system-wide installation or `~/Library/Audio/Plug-Ins/Components/` for user installation.
- Copy the `.vst3` file to `/Library/Audio/Plug-Ins/VST3/` for system-wide installation or `~/Library/Audio/Plug-Ins/VST3/` for user installation.

### Windows
- Copy the `.vst3` file to your VST3 plugins folder (usually `C:\Program Files\Common Files\VST3`).

## Usage

The PCM42 Delay plugin is designed to be intuitive while preserving the workflow of the original hardware:

- **Delay Time**: Controls the time between the initial signal and the delayed signal (5ms to 2000ms)
- **Feedback**: Controls how much of the delayed signal is fed back into the delay line
- **Mix**: Blends between the dry and wet signals
- **Input Gain**: Controls the input level and saturation amount
- **LFO Rate**: Controls the speed of the LFO
- **LFO Depth**: Controls how much the LFO affects the delay time
- **LFO Shape**: Choose between Sine, Triangle, Square, and Random shapes
- **Sync to Host**: Syncs the LFO to your DAW's tempo
- **High Pass**: Controls the cutoff frequency of the high-pass filter in the feedback path
- **Low Pass**: Controls the cutoff frequency of the low-pass filter in the feedback path

## Development

This plugin was built using the JUCE framework and C++. It implements:

- Accurate delay line with modulation
- Saturation emulation on the input and feedback path
- Filtered feedback path
- Multiple LFO shapes
- Parameter automation and state saving

## License

© 2023 Savta. All rights reserved.

## Credits

- Original hardware design by Lexicon Inc.
- Plugin developed by Savta 