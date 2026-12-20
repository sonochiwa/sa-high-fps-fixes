High FPS Fixes v{version}
https://github.com/sonochiwa/sa-high-fps-fixes

GTA San Andreas 1.0 US plugin. Requires an ASI loader.

Installation
  Place HighFpsFixes.asi and HighFpsFixes.ini together in the game or
  scripts directory. All settings are in one INI.
  Upgrading from 1.x or a preview requires replacing the ASI and INI.
  Save old settings first and reapply them manually. Restart after editing.

Configuration language
  The default INI is in English. For Russian or Brazilian Portuguese,
  copy HighFpsFixes.ini from locales\ru or locales\pt-BR beside the ASI.
  Use only one INI. Back up your custom settings before replacing it.

HighFpsFixes.ini
  enabled = true or false. targetFPS = 30-1000 for handling response.
  Set log = true in [general] to diagnose invalid settings.
  [framerate] Set 20-1000 FPS. Use off to disable a cap.
  The lowest active cap wins.
  [physics] Use off to disable a fix or inherit to use targetFPS.
  A number sets its own rate (30-1000 FPS, parachute 30-120).
  For example, carSteering = 60 changes car steering only.
  [response] Use 10-10000 milliseconds or off. Larger values slow the response.

Other settings in the same file
  Use only true or false for switches. Strengths accept 0-100%.

Created by sonochiwa. MIT license.
