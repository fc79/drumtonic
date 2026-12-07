# Drumtonic: the manual

Drumtonic turns the M-Vave FM-1 into a drum machine with 10 synthesized channels (BD SD CP CH OH LT MT HT RS CY),
32 patterns of up to 64 steps, 16 kits, a reverb with five types, a delay and a master. The sound engine is described in
[DRUMS.md](DRUMS.md).

The knobs and gestures on an A4: the cheat sheet, [white to print](cheatsheet/drumtonic-cheatsheet-light.pdf) or
[black for a screen](cheatsheet/drumtonic-cheatsheet-dark.pdf).

## The screen

<p align="center">
<img src="screens/steps.png" width="240" alt="STEPS: the knobs on top, the 10 channels by 16 steps, the state band">
<img src="screens/sound.png" width="240" alt="SOUND: the knobs on top, the channel and its banks, the state band">
</p>

The screen has three bands:

- **Top**: the 4 knobs, level with the real ones. The dots under them show the banks of the page.
- **Middle**: the page.
- **Bottom**: the state. It shows the channel, the page, the part's length and the pattern. It takes the channel's
  colour, turns red while recording and white for a message.

Turning a knob shows its name and value large over the page for a second. A gesture such as a paste or a save
ends in a large two-word message (`PASTE` / `P5`, `SAVED` / `KIT 3`). When something cannot be done, its first
word is grey (`NOTHING` / `TO PASTE`).

Before something is lost, a question fills the page (`CLEAR THE PATTERN?`, `ERASE KIT 5?`, `REPLACE KIT?`): HOME
answers NO and SEL answers YES, shown in large letters in the order the two buttons sit on the panel.

## How it works

1. **A button, a page.** A button opens its page; pressed again, it opens the page's next bank. The open page's
   button is lit, and the others that open something glow.
2. **The knobs accelerate.** Turned slowly they move one step a click. Turned faster they move 2, 4 and up to 6 steps a
   click, so a quick turn crosses 0-127 in about a turn and a half. TEMPO, SWING, RATE, MICRO, switches and short ranges
   always move one step.
3. **The black keys 1-10 are the channels.** On LIVE they mute; on every other page they pick the channel. They
   light the same way everywhere: bright when the channel plays, dim when silent, dark when muted. The chosen
   channel blinks while stopped. A channel in solo blinks slowly, and the others stay dark. While playing, it stays lit and dips on each hit; the white keys show the playhead
   the same way. Black key 11 held with white keys sets the channel's accents.
4. **The three encoders on the left** work on every page. SELECT picks the channel (1-10, then ALL, and round again to
   1). On SEQ, PRESETS sets the part's length and ALGORITHM shifts its steps. In a list, SELECT picks the row and
   ALGORITHM sets the value.
5. **Hold a step and turn.** On SOUND, a knob locks that step's value (a p-lock). ALGORITHM sets its condition.
6. **Hold a button to see what it does.** Any button held alone for 0.4 s (except SEL, PLAY and REC) shows a guide over
   the page, one gesture per row; letting it go then does nothing else. A shorter press is a tap.

<p align="center"><img src="screens/guide.png" width="240" alt="HOME held: its guide"></p>

## The pages

### HOME: LIVE, SONG and SETTINGS

<p align="center">
<img src="screens/live.png" width="240" alt="LIVE: the pattern, its kit, the meters">
<img src="screens/live-next.png" width="240" alt="LIVE: the next pattern waiting">
</p>

**LIVE** is the page to play from.

- **Patterns.** The white keys pick the pattern (OCT- and OCT+ switch between 1-16 and 17-32). While playing,
  the next pattern starts at the end of the pattern: `>P2` waits at the top, grey.
- **Where the pattern is.** While it plays, a bar across the screen fills up with the pattern, cut every 4 steps
  (a wider cut every 16). It is grey, and white while a next pattern waits: it changes when the bar is full.
- **Chains.** Hold a pattern key and tap others: a chain, played in that order.
- **Mute.** The black keys mute the channels (LIVE is the only page where they do).
- **Solo.** HOME + a black key plays that channel alone, from any page; HOME + another black key adds it to the solo,
  and HOME + a soloed key takes it out. A channel in solo has a white `S` over its column, and the names of the channels
  it silences turn dark grey (a muted name stays red). The bottom band says `SOLO BD` (`SOLO BD+1` with two) on every
  page, and the soloed black key blinks slowly.
- **Meters.** Each channel's column shows how loud it plays, in its colour (see [Meters](#meters)).
- **Knobs**: TEMPO, SWING, and the master filter's RESO and FILTER.
- **The kit.** The pattern's kit is shown at the top right, large enough to read standing up. `KIT 3*` means it
  has edits not yet saved, and `>KIT 1` shows the next pattern's kit.
- **Beat repeat.** A tap on ARP turns it on (ARP lit, `REPEAT` in the bottom band) and another turns it off. While
  it is on, holding white key 1-4 repeats the last 1/4, 1/8, 1/16 or 1/32: the slice plays once as it is, then again
  and again while the key is held. Another of those keys while it loops changes the length, taking a piece of the
  loop you hear. If the slice had no hit yet, it repeats the slice of the last hit, so it never repeats silence.
  Let go, and the pattern is where it would have been. Beat repeat changes nothing in the pattern, and leaving
  HOME or stopping ends it. HOME + a white key still picks a pattern.

HOME again opens **SONG** (below), and once more **SETTINGS**: CLOCK, REC, CLEAR PATTERN, FACTORY KITS, CPU (the
load), VERSION, POWER. SELECT picks a row, SEL runs it. REC is GRID or FREE: how hits are recorded (see Playing by
hand). From any other page, HOME opens LIVE.

### SONG: songs

<p align="center">
<img src="screens/song.png" width="240" alt="SONG: a song's rows, row 1 playing, row 2 chosen">
<img src="screens/live-song.png" width="240" alt="LIVE while a song plays: its row and count">
</p>

A **song** is a list of rows played one after the other. A row is a pattern or a chain (up to 16 patterns), played
1 to 64 times, with its own mutes. A song holds up to 64 patterns in all its rows, ends by looping (LOOP) or stopping
(STOP), and has its own tempo. There are 8 songs: PRESETS picks one.

- **The list.** At the top the song, its tempo and the row chosen (`2 / 4`), with a strip of the rows, each as long
  as it plays. Each row shows its patterns as small boxes (a chain longer than six goes on a second line; a pattern
  with no steps is an empty box), its times (`x4`), and ten marks for its mutes in the black keys' order (a full
  mark plays, a red line is muted). The last line is END, with LOOP or STOP.
- **Writing a row.** SELECT picks a row. A white key makes it that pattern; hold a white key and tap others to make
  it that chain, written when you let go of the first. Nothing starts playing. On END a white key adds a new row
  (x1), and END stays chosen so you can add the next one straight away. OCT- / OCT+: patterns 1-16 / 17-32.
- **Times and end.** ALGORITHM sets the row's times (x1-x64); on END it sets LOOP or STOP.
- **Mutes.** A black key mutes or opens that channel in the row chosen (the bottom band says `OH MUTED` / `OH ON`,
  and the black keys' lights show the row's mutes). When a row starts, its mutes become the ones you hear; you can
  still change them by hand until the next row. A song where no row has mutes leaves your mutes as they are.
- **Tempo.** Knob 1 sets the song's tempo. A song takes the tempo playing when it gets its first row.
- **Copy, insert, delete.** GLO pressed and let go copies the row chosen, GLO + SEL inserts the copy there, GLO + REC
  deletes the row. On END, GLO + REC clears the whole song after **CLEAR SONG 2?** (SEL yes, HOME no).
- **From a chain.** An empty song with a chain just made on LIVE says `SEL: FROM THE CHAIN`: SEL on END makes that
  chain its first row.
- `SONG FULL` says a song has its 64 patterns (a chain too long for what is left is cut there).

**Playing a song.** On SONG, choose a row and press SEL: stopped, the song is ready from that row (its tempo and its
first pattern's kit at once) and PLAY starts it; playing, the song goes there when the pattern playing ends. Each
row's pattern brings its kit, as in a chain. LOOP comes round to row 1; STOP stops after the last row (STOP is also
sent to MIDI). On LIVE, `SONG 1` and `ROW 2/4` are where the kit was, the row's count is beside the pattern
(`2/4`), and on its last pattern the next row's pattern shows instead (`>P2`) with the bar white. While a song is on,
TEMPO on LIVE is the song's tempo (with CLOCK on EXT, the clock's). On a computer's clock, a song that ends with STOP goes silent but the steps keep
counting: a pattern or a chain picked then starts in time, when that silent pattern ends.

**Leaving a song.** Pick a pattern by hand: a white key on LIVE (or a chain), or HOME + a white key from any page.
It starts when the pattern playing ends, as usual, and the song stays as it is: SEL on a row plays it again. On the
SONG page the white keys write, so leave from LIVE or with HOME.

**Recording a song by playing it.** On SONG press REC (a song with rows asks **REPLACE SONG 2?** first). The bottom band
turns red, `REC SONG 2`. Now the white keys launch patterns and chains and the black keys mute, as on LIVE, and the song
writes itself as you play: each time a pattern or a chain goes round whole, its row's times go up; leave a chain halfway
and the patterns played make a row of their own. Mutes are taken a pattern at a time: a mute changed in a pattern's last
quarter counts from the next pattern (pressed just before the bar, it lands on the bar). You can go to LIVE and back
while recording. The song being recorded can't be edited meanwhile (`END REC TO EDIT`); other songs can. REC or STOP
ends it (so does opening another page, or a full song: the music goes on), and the song keeps the tempo playing.

### SEQ: STEPS

<p align="center">
<img src="screens/steps.png" width="240" alt="STEPS">
<img src="screens/step-held.png" width="240" alt="A step held: micro timing, ratchet and RAMP">
</p>

The 10 channels by 16 steps; OCT- and OCT+ show steps 17-64. With a pattern longer than 16 steps, a row of
segments over the grid shows its parts of 16: the one on screen white, the one playing grey. OCT+ is lit while there
are steps after the ones shown, OCT- while there are steps before. The white keys are the chosen channel's steps.
A tap turns a step on or off. An empty step turns on as you press it, so you can press, hold and turn in one go.

- **Knobs**: RATE (1/16, 1/16T, 1/32, 1/8T), MICRO, REPEAT (note repeat's rate) and QUANT. While you hold a step,
  knobs 3 and 4 are RATCH and RAMP; let go and they are REPEAT and QUANT again.
- **QUANT** pulls a channel's micro timing toward the grid as it plays: 0 % plays it as recorded, 100 % on the
  grid. The steps keep their timing, so turning back gives it back; the cells show what you hear, and MICRO with a
  step held shows the timing as recorded. Each channel of each pattern has its own QUANT; another pattern keeps its
  own. SAVE keeps QUANT as it is, with the patterns.
  - With one channel selected, QUANT shows and changes that channel's only; GLO + QUANT puts it back to 0 %.
  - With ALL selected, QUANT shows the highest of the channels' values, and turning it gives every channel that
    value plus the turn: with CH at 30 % and SD at 100 %, ALL shows 100 %, and turning it down to 90 % puts both
    at 90 %. GLO + QUANT puts every channel back to 0 %. To keep different amounts, set each channel on its own.
- **Part length.** PRESETS sets the chosen part's length: 1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 32 or 64 steps (with
  ALL selected, every part's). A longer length copies the steps, and going back gives the original. Parts of
  different lengths loop on their own, and the next pattern starts at the end of the longest part.
- **Shift.** ALGORITHM moves the channel's steps one step a click (with ALL selected, every channel's).
- **Condition.** Hold a step and turn ALGORITHM: clockwise 95 % to 5 %, anticlockwise FILL, NOT FILL, then the
  cycles 1:2 to 8:8; 100 % in the middle.
- **Micro timing.** Hold a step and turn MICRO (or press OCT+ / OCT-): 1/24 of a step later or earlier per click,
  up to 23/24 either way. The knob pauses at 0 before crossing to the other side. GLO + MICRO puts the step back
  on the grid. The step's cell moves that way on the screen.
- **Ratchet.** Hold a step and turn RATCH: 1 to 8 hits, evenly through the step. ARP does the same a press at a
  time, going round from 8 back to 1. The cell shows a dot. A ratchet always plays to its last hit.
- **RAMP.** With a ratchet of 2 hits or more, hold its step and turn RAMP: each hit louder or softer than the one
  before. DOWN 1 % to 100 % (shown `-1%` to `-100%`) starts at the step's velocity and goes down, at 100 % to the
  softest; UP 1 % to 100 % (`+1%` to `+100%`) starts low and comes up to the step's velocity. FLAT, in the middle, plays
  every hit alike. How much softer a hit sounds is the sound's VEL (OSC's and NOISE's, see [DRUMS.md](DRUMS.md)): at VEL
  0 every hit sounds alike. One click is 1 %, turning faster moves further, and the knob pauses at FLAT before crossing
  to the other side. The bar grows from the middle: left for DOWN, right for UP. On a step of one hit the band says
  `RATCH FIRST`, and a ratchet set back to one hit loses its RAMP. A RAMP uses one of the places that knob motion and
  p-locks share, one for each channel of a pattern that has any (`MOTION FULL` when none is left).
- **Note repeat.** A tap on ARP turns it on (`RPT 1/4` in the bottom band) and another turns it off; leaving SEQ
  turns it off too. While it is on, a black key repeats its channel while held: a hit at once, then evenly at the
  rate. The rates are 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/16T, 1/32 and 1/32T, set with REPEAT or ARP held + white keys
  1-8. With REC on, each hit is recorded on the nearest step, one hit a step (with REC on FREE, with its micro
  timing).

A lock, a condition, micro timing, a ratchet and its RAMP are all copied, pasted, cleared, undone and saved with the
step. To copy a step, hold it and press and let go GLO (`COPIED` / `STEP 3`); then, on this channel or another, GLO +
a white key pastes it there.

### EDIT: SOUND and LIBRARY

<p align="center">
<img src="screens/sound.png" width="240" alt="SOUND: OSC">
<img src="screens/library.png" width="240" alt="LIBRARY">
</p>

**SOUND** is the chosen channel's sound in eight banks: OSC, MOD, AMP, NOISE, N.ENV, OUT, CHANNEL (level, pan,
the reverb and delay sends) and LIBRARY. EDIT again or OCT+ opens the next bank, and OCT- the one before. The white
keys are the steps here too, for p-locks: hold a step and turn a knob.

**LIBRARY** lists 59 factory sounds (the kits' and 33 more: kicks, snares, hats, toms, congas, cowbell, clave,
shaker, cymbals, effects) and 64 places for yours. SELECT moves through the rows (ALGORITHM 8 at a time), and the
channel plays each one at once, in the running pattern. SEL loads it with its name. GLO + SEL saves the channel's
sound (on a factory row, into the first free place). GLO + REC deletes one of your sounds.

On SOUND, GLO pressed and let go copies the channel's sound, and GLO + a black key pastes it onto another channel,
with its name and sends.

### ENV: MIX and the kits

<p align="center"><img src="screens/mix.png" width="240" alt="MIX"></p>

Every channel's level and meter. In each column the coloured bar is the channel's LEVEL and the white one how loud
it plays; the last column, **MST**, is the mix going into the limiter, with the limiter's cut in amber coming down
from the top (see [Meters](#meters)). The black keys pick the channel, and the knobs are its LEVEL, REV and DLY (the
sends) and PAN.

The 16 white keys are the **kits** 1-16, and the row of 16 squares under the meters shows them in the same order:
white the kit playing, light grey a saved kit, dark an empty place. A tap loads a kit, and a tap on the kit already
playing takes it back to its saved version; an empty one says `EMPTY KIT`. GLO + a white key saves the kit there
(over another saved kit it asks first). GLO + REC asks `ERASE KIT 5?` and empties the place of the kit playing: the
sound goes on until another kit is loaded, and a pattern that had that kit keeps its sound.

**Each pattern has its kit.** A pattern takes the kit playing when it gets its first step, a kit loaded here
becomes the playing pattern's kit, and a pasted pattern brings its own. A pattern that starts with another kit
loads it, effects included, just before its first hit (in a chain too). The edits of a kit are kept while another
plays; SAVE stores every kit, and its LED blinks while any kit has edits not saved.

### LFO

<p align="center"><img src="screens/lfo.png" width="240" alt="LFO"></p>

The pattern's 8 LFOs. To put one on a knob, hold LFO and turn that knob. SELECT picks an LFO. Each row shows
the channel and knob it moves, then its RATE, TRIG when it is on, SHAPE and DEPTH (`1/16 TRIG S&H +20`). LFOs
move only while the pattern plays. The four knobs:

- **RATE**: how long one cycle lasts, from 1/32 to 16 bars (SYNC and TRIG) or from 0.05 to 20 Hz (FREE).
- **SHAPE**: TRI (triangle), SAW, SQR (square) or S&H (sample & hold).
- **DEPTH**: how far the LFO moves its knob, from -100 to +100 %. A minus turns the shape upside down.
- **SYNC**: when a cycle starts. The values are SYNC, TRIG and FREE, from left to right.
  - **SYNC**: in time with the bars, counted from PLAY.
  - **TRIG**: again at every hit of the LFO's channel: its steps, each hit of a ratchet, the keys and MIDI.
    Between two hits the LFO keeps looping at its RATE. Until the channel's first hit it runs as on SYNC.
    Each hit starts the shape from its beginning: TRI and SAW from the bottom, SQR from the top.
  - **FREE**: at its own speed in Hz, whatever the tempo.

**Sample & hold** picks a random value between -DEPTH and +DEPTH and keeps it until the next one. It picks a new
value at the end of every cycle, and on TRIG at every hit too:

- **On SYNC**, once per RATE, in time, whether the channel plays or not. On 1/16 the value changes every 16th.
- **On FREE**, once per RATE in Hz: on 4 Hz, four times a second.
- **On TRIG**, at every hit of the channel. RATE then only sets how long a value lasts while the channel is silent:
  - RATE longer than the gap between two hits (1 BAR on a hat that plays eighths): one new value per hit, and
    only then. This is the usual setting, for a hit that is different every time.
  - RATE shorter than the gap (1/32 on the same hat): a new value at every hit, and more between the hits.

### FX: REVERB, REVERB 2, DELAY, DELAY 2, MASTER, COMP

<p align="center">
<img src="screens/reverb.png" width="240" alt="REVERB: CLASSIC on ALGORITHM">
<img src="screens/delay.png" width="240" alt="DELAY">
<img src="screens/master.png" width="240" alt="MASTER">
<img src="screens/comp.png" width="240" alt="COMP">
</p>

FX again or OCT+ opens the next bank, OCT- the one before. The sends are on MIX and on SOUND's CHANNEL bank.

- **REVERB**: DECAY, PRE DLY (0-100 ms before the reverb starts), SIZE (10-100 %, the space glides as you turn it)
  and TONE. ALGORITHM picks the type, shown large in the middle of REVERB and REVERB 2:
  - **CLASSIC**: the reverb of the earlier versions.
  - **PLATE**: bright and dense.
  - **HALL**: a large space with a long tail.
  - **ROOM**: a small, close space.
  - **GATED**: a dense burst cut short; DECAY sets how long it lasts.

  A new type fades the old tail out and starts afresh. The reverb returns at unity gain; each channel's REV send sets
  how much it gets. A kit saved with an earlier version plays CLASSIC, as it did.
- **REVERB 2**: HP IN, MOD and WIDTH. HP IN is a high-pass on what goes into the reverb, shown as its cutoff (20 Hz
  to 1 kHz), so the low end stays dry. MOD moves the tail slowly, as a real space does; WIDTH goes from mono (0 %)
  to full stereo (100 %).
- **DELAY**: time as a note value, feedback, tone and TAPE (0 is a clean digital delay; turned up, it adds wow,
  flutter and saturation).
- **DELAY 2**: HP IN, a high-pass on what goes into the delay shown as its cutoff in Hz, ping-pong, and TO REV: how much
  of the delay's echo goes on into the reverb (0 % none, 100 % all of it), so the echoes fade into the space. It is
  saved with the kit; a kit saved with an earlier version starts at 0 %. BITS crushes the echo as it leaves the
  delay: OFF, then 12 down to 1 bit (the delay itself keeps 14 bits). Each
  repeat is crushed once, and TO REV takes the echo as it is heard; it is saved with the kit, OFF in an older one.
  Like the reverb, the delay returns at unity gain.
- **MASTER**: DRIVE; FILTER, a 24 dB/octave low-pass below the middle and high-pass above it (shown L1-L64,
  OFF, H1-H63; its cutoff and RESO glide to the knob in about 15 ms, so a sweep is smooth; turned to OFF it opens
  up and then fades to the dry sound, and from OFF it comes in open and closes to the knob, with no click); RESO,
  from none to a peak of +17 dB; GAIN dB, from -24 to +12 dB in half dB, the level into the
  limiter (it stops at 0 dB on the way across; a kit saved with an earlier version is at 0 dB). The page shows the
  level going into the limiter and how much the limiter takes off; turning a MASTER knob shows the level under its
  value.
- **COMP**: THRESH, RATIO (1:1 is off), ATTACK and RELEASE in ms, with a soft knee and automatic make-up. PRESETS
  is the sidechain high-pass (OFF, 60, 90, 150 Hz), so the kick drives it less. ALGORITHM is dry/wet, for parallel
  compression. The page shows the level going into the compressor, with THRESH as an amber line on it, and the gain
  reduction.

The master's chain, in order: the channels and the two returns, DRIVE, COMP, FILTER, GAIN, then a look-ahead
limiter that is always on. It does nothing under -0.2 dBFS and stops every peak at the ceiling.

### Meters

The meters show peaks in dB, where 0 dB is the loudest the output can carry. A bar jumps up at once and falls 60 dB
a second; a tick holds its highest point for 2 seconds.

- **The master** (MASTER, MIX's MST column, COMP): -24 to +3 dB. A grey line marks the limiter's ceiling (-0.2 dB):
  past it the bar turns red, and the red part is what the limiter takes off. The limiter's cut is shown in amber,
  0 to 24 dB, as COMP's gain reduction.
- **The channels** (MIX, LIVE): -72 to +3 dB, after each channel's LEVEL and PAN, the louder side.
- The MASTER knob, the volume of the jack, comes after them: turning it does not move the meters.
- They read a sample now and then, not every one, so they cost the sound engine nothing: a hat's or a cymbal's peak
  may read a few dB low.

## Buttons and gestures

| | |
| --- | --- |
| PLAY | play and stop |
| REC | record: hits on white keys 1-10 (except on LIVE and SONG) and knob moves; on SONG, record a song |
| SAVE | saves everything: the sound, the 16 kits, the 32 patterns (with their QUANT) and the 8 songs. It works while playing too; the sound goes on |
| SEL | held: FILL. In a question: yes (HOME: no). In a list: run the row (SONG: play from it) |
| ARP | HOME: beat repeat. SEQ: note repeat. A step held: its ratchet, 1 to 8 hits |
| MASTER | the volume of the jack (headphones, line); USB audio stays at full level |
| GLO, let go with nothing else pressed | copy what the page shows: the step held, the channel's part on STEPS, its sound on SOUND, the LFO on LFO, the row on SONG, otherwise the pattern (`COPIED` / `STEP 3`). Held, its guide says what letting go copies and what a key pastes |
| GLO + a key | paste there what you copied before (a step copied: a white key on STEPS or SOUND, on any channel) |
| GLO + REC | clear; on MIX, erase the kit playing; on SONG, delete the row (on END, the song) |
| GLO + a knob | remove that knob's motion and LFO |
| HOME + a white key | pick a pattern from any page |
| HOME + a black key | solo the channel (again: out of the solo) |
| HOME + REC | the pattern as last saved |
| HOME + OCT- / OCT+ | undo / redo |

**Knob motion.** With REC on and the pattern playing, turn a sound knob: the movement is recorded on the steps it
passes and plays back gliding from step to step. Turned without REC, the knob takes over for one pass.

**Playing by hand.** On SEQ and EDIT a black key plays its channel while stopped; while playing, only with REC on, and
then the hit is recorded. With REC on, the white keys 1-10 are the channels (except on LIVE and SONG). The keys have no
velocity: a hit by hand plays at 100, and accents come from the steps. A hit goes on the step nearest to what you were
hearing when you pressed the key; with SETTINGS > REC on FREE it also keeps how early or late it came, up to half a
step, as that step's micro timing (over what the step had). The same goes for notes over MIDI (from when the FM-1 takes
them) and for note repeat. A hit by hand leaves the jack about 9 to 11 ms after the key.

**Undo.** HOME + OCT- goes back to before the last change, and HOME + OCT+ goes forward again. It covers the patterns,
motion, p-locks, conditions, micro timing, QUANT, LFOs, the sounds, the kit's sends and the effects. It does not cover
the tempo, mute, solo, SETTINGS, the songs, or what is already saved. A change is one button press, a knob or an encoder
until 1 s without a click, the keys until 2 s without a tap, or one REC pass. Undo is kept in memory until power-off.

Undo also takes back a pattern picked (on LIVE or with HOME + a white key, playing or stopped): HOME + OCT- brings
back the pattern, chain or song that was playing before (`UNDO` / `PATTERN`), and HOME + OCT+ the one picked again.
A pick still waiting is taken back at once; once it plays, the one before comes back at the end of the pattern, as a
pick does. A song comes back at its row and round. Picks and changes share one order: HOME + OCT- takes back the
newest of the two. Not while a song is being recorded.

**At power-on** the first pattern plays under a playhead, then the screen shows the name, the version and the
identity until a key or a button is pressed (that press only closes it).

## MIDI and USB

- **In**, over USB and the TRS jack: notes 36-45 on any channel play channels 1-10, and record with REC on.
- **Out**, over USB: every hit the sequencer plays and every channel hit by hand, as notes 36-45 on channel 10,
  plus the clock (24 a quarter), START and STOP.
- **Following a clock** (SETTINGS > CLOCK: EXT): the DAW starts and stops the FM-1. TEMPO on LIVE shows the clock's
  tempo, or `---` when no clock comes in, and its knob changes nothing (`EXT CLOCK SETS TEMPO`). The swing and the
  delay's time follow the clock. SAVE while playing does not disturb it.
- **USB audio**: the computer sees the FM-1 as a 16-bit stereo audio input and records what it plays (its 24 bits
  rounded to 16 with dither), at full level whatever the MASTER knob says, about 9 ms late.
- **Timing**, measured on a Mac: as the master, the FM-1 sends each clock and note when its sound leaves the jack
  (within about 0.5 ms); following a computer's clock, the jack plays within about 2 ms of each clock. USB audio is
  1.8 ms behind the jack, and the Mac reports that much more latency for it, so a DAW that compensates its inputs
  lines the two up. The first hit after a computer's START is 7 to 11 ms late (a sound takes 7.3 ms to come out):
  start playback a bar before what you record.

## The processor

Drumtonic runs both of the chip's cores at 320 MHz, always. In each block of 16 frames, half of the sounding
channels and the reverb are rendered on the second core. The result is the same, bit for bit, as on one core. If
the second core ever fails to answer, the screen says why and the FM-1 restarts. SETTINGS > CPU shows the load and
what runs.

## What is kept

SAVE writes the sound, its sends and effects, the 16 kits and the 32 patterns with their lanes and LFOs. The settings
(kit, tempo, pattern, channel, clock) and the 8 songs are saved with SAVE too, and nothing else is written by itself.
SAVE is lit while a song has changes. A kit is written as soon as you save it on MIX or erase it, and so is a library
sound when you save or delete one; the sound goes on while they are written.

These are the places the FM-1 firmwares share: the settings and the songs at 0xFC000, kits 1-8 and the patterns at
0xF4000-0xF9FFF, the library at 0x97000 and 0x9B000, kits 9-16 at 0x9F000. An earlier Drumtonic still finds
kits 1-8. **A save replaces what another FM-1 firmware kept there**, so back up first:
[BACKUP.md](BACKUP.md).

Drumtonic reports itself as `FM-1_987`.

## Backup and restore

A backup keeps everything SAVE writes in one small file (`.dtbak`, about 19 KB): the settings and the songs, the 16
kits, the 32 patterns with their lanes and LFOs, and the sound library. It holds what was saved, not edits made since
the last SAVE. You can keep it on the computer, put it back later, or send it to someone else with an FM-1.

**From the browser.** Open the installer page in Chrome or Edge, go to the **Backup** tab and connect the FM-1 over
USB.

- **Close your DAW first**: if it sends the FM-1's MIDI back to it, the backup fails.
- **Back up the FM-1**: press **Back up**. The saves are read in under a second, nothing on the FM-1 changes, and
  the browser asks where to save the file. The FM-1 shows BACKUP / SENT.
- **Restore a backup**: press **Choose backup file**, or drop the file on the page. The page shows when the backup
  was made, with which Drumtonic, and what it holds. Press **Restore**: the FM-1 asks **REPLACE ALL SAVES?**.
  **SEL** says yes, **HOME** says no, and after a minute without an answer it is a no (RESTORE / CANCELLED, nothing
  changed). After yes the FM-1 shows RESTORE / WRITING, writes the saves and restarts with them. Do not unplug it
  until it has restarted.

**A restore replaces every save on the FM-1**, and what the backup has empty is empty afterwards. To keep what is
there now, back it up first. This holds for a backup someone sends you too: it brings their kits, patterns, library
and settings, all together, never one kit alone.

**From the command line**, with the same files:

```sh
python3 tools/fm1_install.py --backup                    # drumtonic-backup-DATE-TIME.dtbak, here
python3 tools/fm1_install.py --check-backup FILE.dtbak   # what a backup holds
python3 tools/fm1_install.py --restore FILE.dtbak        # the FM-1 asks first, on its screen
```

A backup of your saves is not a copy of the whole memory. That one keeps everything, the firmware and the unit's
own key too, and it is for repairs: [BACKUP.md](BACKUP.md).

## If it goes wrong

If an install is cut off, power-cycle the FM-1 and run the install again. If Drumtonic fails to start twice, the
FM-1 opens a USB rescue by itself. You can get there yourself by holding **OCT-** while switching on, and
install a working package from it.

## On a computer

The installer page's **Try** tab plays Drumtonic in the browser, without an FM-1: the same firmware, on a drawn
panel. Play it with the mouse (Shift and click holds a button down), the computer's keyboard (the keys are written
under each control) or a MIDI controller. Point at a control to read what it does. What you save is kept until the
page closes.

`tests/run_host.sh tests/scripts/drumtonic_fm1_tour.txt` runs the firmware on the computer and writes the screens
and the sound to `build/host/`. `tools/docs_screens.sh` makes the screenshots of these pages, and
`tests/run_tests.sh` runs the whole test suite.
