# Selene. — Nocturnal Tidal Reverb & Lunar Halo

**Emperess Corp** | Stereo Audio Effect (macOS Universal AU + VST3 + Standalone, Windows VST3 + Standalone)

**Selene.** is the nocturnal space that completes the Emperess Corp triad alongside *Tomb. Drone* and *Tomb. Valve* — a dark tidal reverb built to sit right between black metal and trip hop.

## Features
- **Cavernous 8-Channel Dark FDN Core:** Mutually prime delay lines, Fast Walsh-Hadamard orthogonal mixing, 4-stage stereo allpass input diffusion, inverted Damp (0% open/airy ~19 kHz, 100% dark cavern ~800 Hz), post-reverb Low Cut (20–800 Hz), and 0–150 ms pre-delay.
- **Sway (Bloodmoon-Inspired Pitch-Modulated Trails):** Slow, deep multi-phase pitch modulation strictly on the wet reverb trails (dry stays 100% locked in tune), going from subtle ghostly shimmer to full seasick ghost-choir drift.
- **Eclipse (Dark Pitch Halo):** Dual-window overlap-add pitch shifter in the reverb halo path (`OFF`, `SUB -12`, `JUST 5TH (-5/+7)`, `DEEP OCT`) routed through a warm dark lowpass filter.
- **Tide (Transient Ducking):** Fast-attack, musical-release envelope follower that ducks the wet return under transients and lets the reverb bloom into the gaps. Tide Input (−24 to +24 dB) sets detector sensitivity, and optional DAW external sidechain (`SC`) can drive Tide independently of the dry input.
- **Varnish:** Tail-only analog soft-clipping saturation and dark tape warmth.
- **Lunar Freeze:** Latchable infinite sustain that suspends the ringing reverb tail into a living, breathing dark pad you can play over.
- **Live Moon Phase Medallion:** Obsidian & warm-gold faceplate with a waxing/waning Moon that tracks Tide bloom and glows pale lunar violet when Freeze is active.

## Building Locally (macOS)
```bash
chmod +x build_mac.sh
./build_mac.sh
```

## Plugin Identifiers
- **Manufacturer:** `Emperess Corp` (`EmpC`)
- **Plugin Code:** `Seln` (`auval -v aufx Seln EmpC`)
- **Bundle ID:** `com.emperesscorp.selene`
