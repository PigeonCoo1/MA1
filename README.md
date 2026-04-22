# A Cube - Minecraft Bedrock Addon

Adds a cute new mob called **A Cube** that spawns in villages, can be tamed with
dirt, and digs up treasures for you once tamed.

Built for modern Minecraft Bedrock (tested against the 1.21.x family).

## Features

- **Spawns in villages** (plains, desert, savanna, taiga, snowy village biomes).
  A background script keeps **2-3 A Cubes** near every village the player
  visits, topping up the count automatically.
- **Tameable with dirt blocks** - right-click it while holding `minecraft:dirt`.
  Tamed Cubes get a brown + grass-green spawn egg color and follow their owner.
- **Sit / Stand** - once tamed, right-click with an empty hand to toggle.
- **Dig mechanic** - every **4-7 minutes** a tamed A Cube burrows into the
  ground, plays a digging animation, and pops back up with loot. Each of the
  following rolls is **independent**, so one dig can produce several stacks:
  - 40% chance: 2-5 dirt **or** grass blocks
  - 1%  chance: 1-2 diamonds
  - 65% chance: 2-5 stone **or** cobblestone
  - 10% chance: 3-5 raw iron **or** iron ingots ("cooked iron")
  - 25% chance: 7-10 coal **or** charcoal
  - 40% chance: 5-10 amethyst blocks **or** amethyst shards

## Install

1. Copy `A_Cube_BP/` into `development_behavior_packs/` and `A_Cube_RP/` into
   `development_resource_packs/` in your Minecraft Bedrock install.
   - Windows: `%LOCALAPPDATA%\Packages\Microsoft.MinecraftUWP_8wekyb3d8bbwe\LocalState\games\com.mojang\`
   - Android: `Android/data/com.mojang.minecraftpe/files/games/com.mojang/`
   - iOS: Minecraft app folder via Files
2. Or zip each folder and rename the `.zip` to `.mcpack`, then open both files
   with Minecraft to install.
3. Create/edit a world and **enable both packs**. The behavior pack requires
   the resource pack (it's listed as a dependency).
4. **Enable the "Beta APIs" experiment** in the world settings - the digging /
   village enforcement is implemented with the `@minecraft/server` scripting
   module.
5. Cheats do **not** need to be on, but if you want to test with the spawn egg
   directly, use creative mode.

## Testing

- Find (or `/locate structure village_*`) a village. Within ~10 seconds of
  being in range (48 blocks of 2+ villagers) you should see 2-3 Cubes.
- Give yourself dirt and right-click a wild Cube until it tames (~33% per feed).
- Right-click a tamed Cube with an empty hand to toggle sit / stand.
- Wait 4-7 minutes (or use `/tickingarea` + AFK); the Cube will start
  spinning + drop items based on the probabilities above.

## Layout

```
A_Cube_BP/                  Behavior Pack
  manifest.json
  pack_icon.png
  entities/cube.json              entity definition + events + taming
  spawn_rules/cube.json           natural biome spawn conditions
  animations/cube.animation.json  server-side anim stubs
  animation_controllers/cube.ac.json
  loot_tables/entities/cube.json  minimal on-death drop
  scripts/main.js                 dig timer + village population control
  texts/en_US.lang

A_Cube_RP/                  Resource Pack
  manifest.json
  pack_icon.png
  entity/cube.json                client entity (texture / model / anims)
  models/entity/cube.geo.json     10x10x10 cube geometry
  textures/entity/cube.png        32x32 dirt + grass texture
  animations/cube.animation.json  idle / walk / sit / dig anims
  animation_controllers/cube.ac.json
  render_controllers/cube.rc.json
  texts/en_US.lang
```

## Notes

- "Cooked iron" is treated as `minecraft:iron_ingot` (smelted raw iron) since
  there is no separate cooked-iron item in Minecraft.
- The dig timer is per-Cube and re-rolls between 4 and 7 minutes each cycle.
- Village detection uses nearby `minecraft:villager_v2` entities as the
  heuristic (works for generated villages even if the bell / structure itself
  is not directly queryable).
