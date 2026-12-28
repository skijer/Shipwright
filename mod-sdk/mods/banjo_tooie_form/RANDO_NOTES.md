# Banjo-Tooie form: randomizer notes

## What ships now (tooie_unlock_modes.c, tooie_unlocks.c, tooie_unlock_catalog.c, tooie_rando.c)

Three choices under Mods > Banjo-Tooie. A seed fixes them for its file (options `banjo_tooie_form.pool.forms_mode`,
`.token_source`, `.moveset_mode`); any other file follows the menu.

| Choice | Decides | Values |
|---|---|---|
| Forms | Mumbo, Dragon Kazooie, Humba Wumba's 8 transformations, Mumbo's 4 | Free, Token Shop, Randomized (14 items) |
| Shop tokens | what the Token Shop takes | Mumbo Tokens and Glowbos, Gold Skulltula tokens, Merged |
| Moveset | Banjo alone, Kazooie alone, 4 shoes, 26 moves | Free, Randomized (32 items), Story (tooie_story.c) |

- Story also decides the pair and Mumbo; Golden Goliath always comes with Mumbo.
- Without a seed nothing is hidden: Randomized plays as Free, and Mumbo Tokens and Glowbos as Merged.
- Own prices: Humba's forms 1 Glowbo, Dragon Kazooie 2 (10 in the seed); Mumbo 2 tokens, Termite 1, Crocodile 2,
  Walrus 3, Pumpkin 4 (12 in the seed). Gold Skulltula and Merged wallets pay double: 44 tokens buy everything, of 100
  (122 merged). The game's Skulltula count is only read.
- Glowbos and Mumbo Tokens join the seed only when the shop takes them (options `glowbos`, `mumbo_tokens`, kept in step
  with the choices). Empty Honeycombs (25) and swim levels (3) stay switches of their own.
- The Randomizer Extras numbers set how many the next seed hides (`<option>_count`, 0 for none): Glowbos and Mumbo
  Tokens up to 30, Egg Nests and Feather Nests up to 50 each. Fewer tokens than the prices ask leave forms unbought.
- Nests are plain items: Banjo's eggs or feathers, plus arrows and seeds or magic for Link, whoever is being played.
- The save editor's changes over a mode's own rule are mod counters (`banjo_tooie_form.override.<name>`: 1 given, 2 taken).
- Bought forms are rando flags and tokens mod counters: both are saved in every file, with or without a seed.
- Older seeds keep their category options (`characters`, `humba_forms`, `mumbo_forms`, `shoes`, `moves`); the moves they
  did not know stay unlocked. An older seed that shuffled none of them follows the menu. Old checkbox values in a config
  or preset turn into the nearest choice.

Pools measured (Balanced): forms + moveset randomized 46; Mumbo Tokens and Glowbos shop 22; Merged shop + randomized
moveset 54; Skulltula shop + Story 0; forms randomized + honeycombs + swim 42.

## Story Mode against the seed's logic

An item is a flag: owning it unlocks its move, which keeps its own controls. The item's button does nothing (refused and
dimmed, as Link's held items are for Banjo); beans, bottles, ocarinas and trade items still work as items.

The logic asks what Link's item does. Where Banjo's own move cannot do it, the item unlocks this as well:

| Item | Also unlocks |
|---|---|
| Any item whose move needs Kazooie | the pair, as the Kokiri Sword does: a seed may hide the sword behind it |
| Longshot, Hover Boots | Kazooie alone, and her Glide |
| Bow, Boomerang, Hookshot, Longshot | Blue Eggs and Egg Aim: eye switches |
| Bow | an egg through a lit torch burns (any blue egg already hits what an arrow hits) |
| Boomerang, Hookshot | an egg breaks beehives and brings Skulltula tokens; the Boomerang's also brings pickups |
| Light Arrows | Blue Eggs hit Ganondorf, Ganon, the trials' cores and sun switches as light |
| Deku Sticks | Fire Eggs, a stick each until the Fire Arrows |
| Hookshot, Longshot | Claw Clamber Boots put on (Z + D-Right) facing a hook target or scarecrow run up to it |
| Megaton Hammer | Bill Drill breaks the Fire Temple's totem |
| Din's Fire | putting the Turbo Trainers on beside unlit torches, webs, red ice or bomb flowers bursts in flames |
| Nayru's Love | no damage while the Wading Boots are on |
| Farore's Wind | in a dungeon, Z + D-Left with the Springy Step Shoes on leaves a wind; again asks to go back to it |

## Collectibles for the future OoT x Banjo combined rando (not items yet)

From Banjo-Kazooie and Banjo-Tooie and their randomizers (Archipelago worlds, BK/BT rando options):

- Jiggies: the main progression currency (BK lairs / BT world entry, Jiggywiggy's challenges).
- Music notes and Treble Clefs (BK note doors; BT note nests, Jamjars' move prices). Notes are rupees until then.
- Mumbo Tokens (BK, Mumbo's spells); Glowbos and the Mega-Glowbo (BT, Mumbo/Humba magic, Dragon Kazooie).
- Jinjos (BK 5 per world, BT 9 families: Jiggies from the Jinjo family houses).
- Empty Honeycombs (health upgrades) and Extra Honeycombs (BK 6 per container).
- Cheato Pages (BT, cheat codes) and Cheato codes; BK Brentilda trivia and Grunty's quiz squares.
- Moves: BK Bottles' lessons, BT Jamjars' silos, Roysten's swim upgrades, Amaze-O-Gaze, Breegull Bash.
- Doubloons (Jolly Roger's Lagoon), Train stations / Chuffy, Warp pads and silos, Stop 'n' Swop items
  (Ice Key, Mystery Eggs), Witch Switches (BK), Boss Hag/Klungo, signposts (hint sources), Nests (eggs/feathers).
