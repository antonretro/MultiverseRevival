---
name: multiverse-mayhem-release
description: Get Multiverse Mayhem videos out — thumbnails (one text, clean frame), channel icon/banner (YouTube template), the upload folder in Videos, titles/descriptions, the weekly release schedule, channel decisions. Use when Anthony asks for a thumbnail, banner, channel art, "where are the videos", upload prep, schedule or pace, or channel/handle questions.
---

# Multiverse Mayhem release

## Channel (decided)
Name **Multiverse Mayhem**, handle **@MultiverseMayhemTV** (the Blubby & Friends channel is being converted; AntonCraft stays
separate because of Nintendo strikes; Anton Labs is for "how to do things with AI"). Setup text: `tools/animation/CHANNEL.md`.
Not "made for kids". Move the channel to its own Google account (strikes can affect every channel on an account).

## Thumbnails
`ep.frame(t, clean=True)` (no HUD, captions, bubbles, cards) + ONE big title text. Frame the shot so the title never covers a
face (lower zoom). Pick the funniest single moment.

## Channel font
Gill Sans Ultra Bold with a gradient + thick outline + shine + shadow (`mvanim.text.title`, `X.GOLD` / `X.SKY`):
the logo, the banner and the HUD counter. Captions and bubbles keep their own fonts.

## Channel art
`python -I tools/animation/branding.py` -> `out/channel_icon.png` (800x800) and `out/channel_banner.png` (2560x1440, design
inside the 2560x423 desktop strip, logo inside the 1546 phone-safe width; previews for desktop/phone/TV).

## The upload folder
`C:\Users\Anthony\Videos\Multiverse Mayhem\` — `Channel art\`, `Ep 0N - Title\Ep 0N - Title.mp4` +
`Ep 0N - Title - Thumbnail.png` (Anthony: files are named after the episode, never just "Episode.mp4"),
`Shorts\Short N (Day Mon DD) - Title.mp4`. Copy a video there ONLY after its render exited OK (a failed render deletes itself).

## Schedule
1 episode every **Saturday** + original Shorts **Tuesday and Thursday**, same time, scheduled in YouTube Studio; keep a 2-3
week buffer; never post several at once. Table in `CHANNEL.md`.
