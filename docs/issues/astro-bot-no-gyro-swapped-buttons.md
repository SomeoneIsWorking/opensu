# Astro Bot gets no gyro and swapped face buttons when launched from Painted Wall

Reported by the player on 2026-12-05 (Fedora, Z01 controller in DS4 mode), relayed by the
`astrobot` session: Astro Bot (own:10) gets no gyro, and square and triangle are swapped, when
launched from Painted Wall. Launched from a terminal (`astrobot_probe play`), both work.

Evidence from the `astrobot` session: AstroHybrid's input relay logs "first motion sample" when it
reads the real pad's motion sensors. It appears in a terminal launch
(`astrobot-linux/env-assets/play-logs/20261204-135346`) and in none of three own:10 launches from
Painted Wall (20261204-141916, 20261204-142028, 20261205-002510). Painted Wall's journal shows
`steamPads=virtual`: the launch gives the game only the virtual pads, which carry no motion sensors.

Expected: a game launched from Painted Wall sees the player's motion sensors and its face buttons
by position, as it does from a terminal.

Priority, the user's words on 2026-12-05: "Even though I asked it a million times to add gyro
support". Gyro passthrough comes first.
