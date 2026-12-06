# AC Baseball Scores

Native OBS Studio plugin that shows **a live baseball game**: the score with team logos, the field with every ball in play, the strike zone with every pitch, live play-by-play, the line score, team stats, win probability and the standings. Made for reaction streams: your audience follows the game through data, without the footage.

[Español](README.md)

## Features

- **League → Game**: MLB, NCAA Baseball, World Baseball Classic, Caribbean Series and the Olympics.
- **Live now**: "🔴 Live now (all leagues)" lists only the games being played right now. Games between innings or in a rain delay stay listed.
- **9 sources**, each separate under "Sources → +": Scoreboard (6 designs, with "▲ 5"), Live field (top-down or stadium perspective, bases, outs and count), Strike zone (each pitch with type and speed), Live play-by-play (in Spanish when OBS is in Spanish), Line score (R-H-E), Game stats, Win probability, Standings and Today's results.
- **Replay dock** (**View → Docks → Baseball · Replays**): go back to any plate appearance and the Live field replays the ball in play, the Strike zone shows its pitches one by one, and the Play-by-play and Win probability go back to that moment with the score, bases and outs as they stood. First, previous, replay, next and "LIVE" buttons; a game line with the runs by inning (click to replay); All, Runs, Hits and Strikeouts filters; speed; automatic replay of every run (back to live after 12 s); optional "REPLAY · ▲ 5" mark; hotkeys in **Settings → Hotkeys**; and the Ko-fi support button.
- **Linked sources**: change the game in one source and every linked one follows.
- **Updates itself** and shows what each version brings.

## Install

Download your platform's file from [Releases](https://github.com/alejox/obs-baseball-scores/releases) and follow `INSTALL.txt`. Then in OBS: **Sources → + → Baseball · …**.

## Data

Scores, plays, pitches, logos and photos come from ESPN's public API; no key or account needed. The API is unofficial and may change without notice. The field shows where each recorded ball in play landed; the flight is an animation, not the real path.

Is it useful? [Buy me a coffee on Ko-fi](https://ko-fi.com/alejoxcode).

GPL-2.0, like OBS Studio.
