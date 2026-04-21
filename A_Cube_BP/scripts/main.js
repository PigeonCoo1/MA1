import { world, system, ItemStack } from "@minecraft/server";

const ENTITY_ID = "cube_mob:a_cube";

const TICKS_PER_SECOND = 20;
const TICKS_PER_MINUTE = 60 * TICKS_PER_SECOND;

const VILLAGE_CHECK_INTERVAL_TICKS = 10 * TICKS_PER_SECOND;
const VILLAGE_RADIUS = 48;
const MIN_CUBES_PER_VILLAGE = 2;
const MAX_CUBES_PER_VILLAGE = 3;
const VILLAGER_THRESHOLD = 2;

const DIG_MIN_TICKS = 4 * TICKS_PER_MINUTE;
const DIG_MAX_TICKS = 7 * TICKS_PER_MINUTE;
const DIG_DURATION_TICKS = 4 * TICKS_PER_SECOND;

function randInt(min, max) {
    return Math.floor(Math.random() * (max - min + 1)) + min;
}

function chance(p) {
    return Math.random() < p;
}

function pickOne(arr) {
    return arr[Math.floor(Math.random() * arr.length)];
}

function dropItem(dimension, location, itemId, count) {
    if (count <= 0) return;
    try {
        const stack = new ItemStack(itemId, count);
        dimension.spawnItem(stack, location);
    } catch (e) {
        console.warn(`[A Cube] Failed to drop ${itemId} x${count}: ${e}`);
    }
}

function performDig(cube) {
    const dim = cube.dimension;
    const loc = cube.location;

    try {
        dim.spawnParticle("minecraft:large_explosion", loc);
    } catch (e) { /* particle id may vary; ignore */ }

    try {
        cube.triggerEvent("cube_mob:start_dig");
    } catch (e) { /* ignore */ }

    system.runTimeout(() => {
        if (!cube.isValid()) return;

        if (chance(0.40)) {
            const item = pickOne(["minecraft:dirt", "minecraft:grass_block"]);
            dropItem(dim, loc, item, randInt(2, 5));
        }

        if (chance(0.01)) {
            dropItem(dim, loc, "minecraft:diamond", randInt(1, 2));
        }

        if (chance(0.65)) {
            const item = pickOne(["minecraft:stone", "minecraft:cobblestone"]);
            dropItem(dim, loc, item, randInt(2, 5));
        }

        if (chance(0.10)) {
            const item = pickOne(["minecraft:raw_iron", "minecraft:iron_ingot"]);
            dropItem(dim, loc, item, randInt(3, 5));
        }

        if (chance(0.25)) {
            const item = pickOne(["minecraft:coal", "minecraft:charcoal"]);
            dropItem(dim, loc, item, randInt(7, 10));
        }

        if (chance(0.40)) {
            const item = pickOne(["minecraft:amethyst_block", "minecraft:amethyst_shard"]);
            dropItem(dim, loc, item, randInt(5, 10));
        }

        try { cube.triggerEvent("cube_mob:stop_dig"); } catch (e) {}
    }, DIG_DURATION_TICKS);
}

function scheduleNextDig(cube) {
    const next = system.currentTick + randInt(DIG_MIN_TICKS, DIG_MAX_TICKS);
    cube.setDynamicProperty("cube_mob:next_dig", next);
}

function isTamed(cube) {
    try {
        const prop = cube.getProperty("cube_mob:is_tamed");
        if (prop === true) return true;
    } catch (e) { /* ignore */ }
    try {
        return cube.getComponent("minecraft:is_tamed") !== undefined;
    } catch (e) {
        return false;
    }
}

function tickDigging() {
    for (const dim of [
        world.getDimension("overworld"),
        world.getDimension("nether"),
        world.getDimension("the_end")
    ]) {
        let cubes;
        try {
            cubes = dim.getEntities({ type: ENTITY_ID });
        } catch (e) {
            continue;
        }

        for (const cube of cubes) {
            if (!cube.isValid()) continue;
            if (!isTamed(cube)) continue;

            let next = cube.getDynamicProperty("cube_mob:next_dig");
            if (typeof next !== "number") {
                scheduleNextDig(cube);
                continue;
            }

            if (system.currentTick >= next) {
                performDig(cube);
                scheduleNextDig(cube);
            }
        }
    }
}

function tickVillageSpawning() {
    for (const player of world.getAllPlayers()) {
        const dim = player.dimension;

        let villagers;
        try {
            villagers = dim.getEntities({
                type: "minecraft:villager_v2",
                location: player.location,
                maxDistance: VILLAGE_RADIUS
            });
        } catch (e) {
            continue;
        }

        if (villagers.length < VILLAGER_THRESHOLD) continue;

        let cubes;
        try {
            cubes = dim.getEntities({
                type: ENTITY_ID,
                location: player.location,
                maxDistance: VILLAGE_RADIUS
            });
        } catch (e) {
            cubes = [];
        }

        if (cubes.length >= MIN_CUBES_PER_VILLAGE) continue;

        const target = randInt(MIN_CUBES_PER_VILLAGE, MAX_CUBES_PER_VILLAGE);
        const toSpawn = target - cubes.length;

        for (let i = 0; i < toSpawn; i++) {
            const anchor = pickOne(villagers);
            const spawnLoc = {
                x: anchor.location.x + (Math.random() - 0.5) * 10,
                y: anchor.location.y,
                z: anchor.location.z + (Math.random() - 0.5) * 10
            };
            try {
                dim.spawnEntity(ENTITY_ID, spawnLoc);
            } catch (e) { /* location may be unsafe; skip */ }
        }
    }
}

system.runInterval(() => {
    try { tickDigging(); } catch (e) { console.warn(`[A Cube] dig tick error: ${e}`); }
}, TICKS_PER_SECOND);

system.runInterval(() => {
    try { tickVillageSpawning(); } catch (e) { console.warn(`[A Cube] village tick error: ${e}`); }
}, VILLAGE_CHECK_INTERVAL_TICKS);

world.afterEvents.entitySpawn.subscribe((ev) => {
    if (!ev.entity || !ev.entity.isValid()) return;
    if (ev.entity.typeId !== ENTITY_ID) return;
    if (isTamed(ev.entity)) scheduleNextDig(ev.entity);
});
