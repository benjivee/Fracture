# FRACTURE

A destruction and physics sandbox that runs in the browser, written in C++ without a game engine and compiled to WebAssembly.
This version has eight regions: an industrial district, a city, Harbor Bay, Green Valley, an airport, a military base, Red Canyon and Fire Mountain. The city has forty blocks now. Hills, a beach and meadows between them let one change into the next. Over 140 buildings, up to 198 m tall, stand because their parts hold each other up,
with cars, trees and street lights between them.
Downtown has skyscrapers, a hospital, a school, police and fire stations, a mall, a cinema, a train station, a hotel and a stadium.
No two buildings are alike: some are round, bent, stepped, twisted or L-shaped, with domes, spires, gables, vaults and saw-tooth roofs (`src/game/shapes.cpp`). A test compares all of them from above.
Break them and they collapse according to what is left. Then repair them, or build your own. None of that is a prepared animation.
What is overloaded warns first: it creaks, sags and leans, then it comes down storey by storey and breaks up on the way (`src/destruction/destruction.cpp`: `judge`, `lean`, `snap`). Blast waves run on and burst windows streets away.

Seventeen kinds of vehicle can be driven or flown: a racer, cars, a police car, an ambulance, a fire truck, a bus, a boat, a ram truck, a bulldozer, a rocket truck, a wrecking crane, a tank, a helicopter, a fighter jet, a bomber, an airliner and a B-2. All of them are on the Q screen, again and again (`Garage::fetch`). They go through walls, as far as their weight and steel allow.
Planes fly by their wings (`Garage::glide`): lift grows with the square of the speed, they bank to turn, tight turns cost speed, and too slow means they stall. With its afterburner the fighter jet breaks the sound barrier, and the boom bursts windows it passes (`Destruction::boom`). Cars lean on their springs and slide when the tyres let go.
Aircraft, tank and crane have bodies cut from smooth outlines (`src/render/airframe.cpp`): when a wing or a fin breaks off, it is still that piece of the aircraft.

The military base hides in the red rocks: three gates in the cliff lead into halls with tanks, a bomber and a B-2 stealth bomber, and a tunnel goes down to a bunker full of nuclear bombs. Outside there are a runway, camouflage nets and a control tower. The bomber drops nuclear bombs: a fireball, a pressure wave that runs through the city, and a mushroom cloud that stands for most of a minute.

There are 24 tools: from hammer, jackhammer, cutter and laser to guns, rockets, pipe bombs, bombs, boosters, a winch and a flamethrower. Timber burns and the fire spreads.

Explosions dig craters into roads, meadows, sand and hills. They stay, can be walked and driven into, and grow with the blast: a rocket leaves a small one, a nuclear bomb one 34 m wide. The ground under buildings and beside water cannot be dug.

There are disasters: a tornado that walks from building to building, an earthquake, a meteor, a meteor shower and a flood.
They use the same forces as everything else, so what falls depends on what is hit.

M opens a map of the whole world: pictures of it from above, taken at that moment, with an icon for every place and a view of what is there. Click a place, a building or any free spot on it to go there.
The game is paused while the map or a menu is open.

Start and stop a recording from the Q screen and watch all of it again, from any side and at any speed. Save it under a name and it stays in your gallery, with a picture, after the page is closed. Y plays the last minute, and the biggest collapse is kept from what set it off until the rubble lies still.

There is weather: rain, storms with lightning, fog and snow. Wind pushes loose things, rain puts out fires, and wet roads are slippery.
Everything that stands on the ground breaks: walls, fences, hedges, bushes, boulders, machines and all buildings. And the map has no visible end: the hills, the woods, the desert and the sea go on past it, and whoever walks far out there turns round after a while.

Every key can be changed on the Controls page of the menu (`src/game/keys.cpp`). The game itself only hears of the usual keys: what is pressed is turned into the usual key for the same thing first.

Everything can be heard: walls, glass, steel, blasts, engines, fire and the city. Every sound is computed when the page loads, there are no recordings.

Harbor Bay has water that things float or sink in, boats to drive, cranes, containers and a freighter that goes down when its hull is holed.
Green Valley has a farm, a windmill, a forest, a brook with bridges and a village. 25 golden gears are hidden in the regions.

The airport has a terminal to walk through, a tower, hangars and airliners that can be flown.
Red Canyon has a dam with a lake behind it and a clay town below it. The water is computed: it runs through whatever hole is made in the dam, down the canyon and between the houses, and pushes on everything in its way. From there it runs on into the industrial area, gets shallower and ends by itself, or leaves for the sea through arches in the southern wall.

Trees carry thousands of leaves that let the sun through and sway in the wind, meadows are covered with blades of grass, sand lies in ripples, water gets clear and foams at the shore, and mountains stand on the horizon. All of it is computed: there are no picture files in the game.

Cars have painted bodies with wheel arches, doors, lamps, glass to look through and seats. Roads show lanes worn by tyres, patches, tarred cracks, oil and leaves at the kerb, walls have streaks from the rain, and there are rooms behind the windows of the towers.

The sea and the city lie in the south, the desert with the canyon and the military base in the west. Going east, sand turns into dry grass and then into green fields; north of those, pine woods climb the foot of Fire Mountain.

Fire Mountain is a volcano with a village at its foot. When it erupts, lava creeps down, sets fire to what burns, pushes over what does not, and cools to rock that can be walked on and driven over.

The regions flow into each other: sand and grass thin out over a hundred metres and more, on the ground, the roads and the roofs, and the haze and the weather change with them. Dirt tracks lead from one to the next.

Most city buildings can be walked through: stairs lead from floor to floor, there are rooms with doorways and furniture, and every floor of the towers has rooms, furniture, light and a lift.
Plant charges inside, or knock the stairs out from under yourself. All of it breaks like the rest.

Every tool is there from the start, at full strength. Five challenges with stars and 17 awards are there for those who want a goal.

![An airliner](docs/pictures/airliner.jpg)

![A fighter jet](docs/pictures/jet.jpg)

![A tank](docs/pictures/tank.jpg)

![Craters in a street](docs/pictures/crater-street.jpg)

![The hole of a nuclear bomb](docs/pictures/crater-nuclear.jpg)

![Driving the racer through the city](docs/pictures/driving.jpg)

![A fire truck near the airport](docs/pictures/trucks.jpg)

![Green Valley](docs/pictures/valley.jpg)

![The dam of Red Canyon breaks](docs/pictures/flood.jpg)

![East City](docs/pictures/east-city.jpg)

![The airport](docs/pictures/airport.jpg)

![From the desert into the green hills](docs/pictures/dust-hills.jpg)

![The town in Red Canyon](docs/pictures/canyon.jpg)

![Lava reaches Cinder Village](docs/pictures/034-lava-village.jpg)

![Fire Mountain behind the woods of Green Valley](docs/pictures/035-fire-mountain.jpg)

![The whole map](docs/pictures/035-map.jpg)

![A tsunami over East City](docs/pictures/033-east-city.jpg)

![A nuclear bomb over the city](docs/pictures/nuke.jpg)

![A tower coming down](docs/pictures/039-tower.jpg)
![The B-2 in its hall](docs/pictures/038-b2.jpg)
![Changing the keys](docs/pictures/038-keys.jpg)
![Behind the fence of the airport the land goes on](docs/pictures/037-east.jpg)
![The secret base in the red rocks](docs/pictures/036-gates.jpg)
![The bunker under it](docs/pictures/036-bunker.jpg)

![The tallest tower comes down](docs/pictures/tower-falls.jpg)

![The map](docs/pictures/map.jpg)

![The character](docs/pictures/character.jpg)

![A tornado](docs/pictures/tornado.jpg)

![A replay](docs/pictures/replay.jpg)

![The gallery](docs/pictures/gallery.jpg)

![A meteor](docs/pictures/meteor.jpg)

![An office high up in Meridian tower](docs/pictures/tower-office.jpg)

![Inside the bank](docs/pictures/inside.jpg)

![Harbor Bay](docs/pictures/harbor.jpg)

![Driving the racer through the city](docs/pictures/driving.jpg)

![A fire truck near the airport](docs/pictures/trucks.jpg)

![Green Valley](docs/pictures/valley.jpg)

![A storm over the city](docs/pictures/storm.jpg)

![Snow downtown](docs/pictures/snow.jpg)

![Downtown](docs/pictures/downtown.jpg)

![The city](docs/pictures/city.jpg)

![Vehicles at the city gate](docs/pictures/vehicles.jpg)

![An air strike on the workshop](docs/pictures/strike.jpg)

![The timber barn on fire](docs/pictures/fire.jpg)

![The district](docs/pictures/district.jpg)

![The challenges](docs/pictures/board.jpg)

![A building losing its front columns](docs/pictures/collapse.jpg)

To play, download [index.html](index.html) and open it in Chrome. It is the whole game in one file.
Controls are in [PLAY.txt](PLAY.txt).

## Build it

You need Linux (on a Chromebook: the Linux development environment), CMake 3.24 or newer, Ninja, Python 3 and Emscripten 7.0.5.
The other parts are downloaded at pinned versions the first time.

    git clone https://github.com/emscripten-core/emsdk && emsdk/emsdk install 7.0.5 && emsdk/emsdk activate 7.0.5
    source emsdk/emsdk_env.sh
    emcmake cmake -S . -B build-web -G Ninja
    ninja -C build-web

The result is one file, `build-web/index.html`.

## Test it

The simulation, with a normal C++20 compiler:

    cmake -S . -B build -G Ninja && ninja -C build && build/fracture_tests

The page, in Chrome, with real key presses inside a locked-down frame:

    (cd tests/browser && npm install)
    node tests/browser/srv.mjs &
    node tests/browser/play.mjs

`drive.mjs 1`, `2` and `3` drive the vehicles, `arms.mjs` fires every new tool, `challenge.mjs` plays the challenges, `base.mjs bomber`, `jet`, `tank`, `heli` and `crane` use the machines of the military base, `base.mjs fetch` gets vehicles from the Q screen, `home.mjs` presses the buttons of the start screen and leaves free play again, `city.mjs` plays through the city, `downtown.mjs` visits the new part of it and brings its tallest tower down, `district.mjs` tries every machine and new tool, `tools.mjs` breaks the building with every tool, `collapse-cost.mjs` measures a collapse on a slowed processor,
`disasters.mjs` starts every disaster, `replay.mjs` watches one again, `record.mjs` starts, stops and watches a recording, `gallery.mjs` saves, names, renames, watches and deletes them, `map.mjs` travels by map, `outlines.mjs` checks the shapes on both maps, `menu.mjs` goes through every menu, `look.mjs` and `body.mjs` take pictures of the screens and the character, `pause.mjs` checks that menus stop the world, `interiors.mjs` climbs stairs, plants charges inside and rides a lift, `regions.mjs` drives a boat, swims and finds a gear, `wilds.mjs` breaks the dam, `weather.mjs` checks the weather, `sound.mjs` checks what is heard and how loud, `menu.mjs` checks the menu and saved settings, `cpu.mjs` measures processor time, `shots.mjs start third steel` saves pictures.

## Where things are

| Folder | What it does |
| --- | --- |
| `web` | The page: loading screen, keyboard, trackpad, full screen. `sound.js` makes and plays the sounds |
| `src/platform` | The few things the game asks of the page |
| `src/materials` | The eight materials: density, friction, bounce, strength, look |
| `src/physics` | Physics world on Jolt: objects, ropes, fixed 60 Hz steps; `land` has the shape of the hills, `climate` says where sand, snow, grass and tracks lie and what the air is like |
| `src/structure` | Load solver: works out how weight travels through a building |
| `src/destruction` | What breaks, how it breaks, what falls, and fire |
| `src/audio` | The mixer: distance, direction, slow motion, and what is left out when too much happens at once |
| `src/player` | Walking, jumping, crouching, swimming, the three cameras |
| `src/tools` | `toolbox` lists the tools and their sets, `arsenal` has guns, rockets, bombs, boosters, winch, laser and flames, `breaker` the hammer, charges and cutter |
| `src/game` | Main loop, `look` for the style of every screen, `map`, `avatar` for how the character moves, `film` for recordings as bytes and `gallery` for the saved ones, district and city, their buildings and machines, dust, screen display and menu. `career` has the rules of challenges and awards, `work` runs a challenge, `board` shows them. `military` builds the base, `works` the factory halls and chimneys, `ramparts` walls, hedges, railings and boulders, `secret` the halls, gates and bunker inside its mountain, `wilds` and `wild_buildings` build Red Canyon, `fire_mountain` the volcano and Cinder Village, `flow` computes water that runs downhill, `slides` has the dam and the flood, `tsunami` the wave from the sea, `volcano` the lava, and `slides_view` how they look and sound, `nuke` has the nuclear bombs, `garage` and `driving` everything that drives and flies, `disasters` has the tornado, earthquake and meteors, `recorder` and `replay` have the replays, `map` draws the map, `outlines` works out the shape of each building for it, and `travel` finds free ground to stand on, `interiors` has the stairs, rooms, lifts and furniture. `weather` changes the sky and pushes, soaks and strikes things. `hearing` decides which sound belongs to what happened. `garage` has the vehicles, `driving` puts the player in them |
| `src/render` | WebGL 2 renderer. `body` has the shapes of the player's character |
| `assets` | The icons, packed into a font by `tools/make_icons.py`: [Lucide](https://lucide.dev), ISC licence, see `assets/icons-LICENSE.txt` |
| `shaders` | Lighting, sky, generated material textures |
| `tests` | Simulation tests; `tests/browser` plays the page |
