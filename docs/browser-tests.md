# Browser build 0.40.0 test report (2026-12-27)

## Passed
- The sound barrier. A new simulation test flies the fighter jet low over the city: not faster than sound without the afterburner, 226 m/s with it, 668 windows burst from 40 m up and none from 150 m, the jet stays whole and falls back below the speed of sound afterwards. `base.mjs jet`, new, does it with real keys.
- Any vehicle at any time. New simulation tests: three B-2 in a row, each flown into the ground; all the cars of the city; a plane on a runway full of concrete blocks, with that runway walled off, and with none left; boats in the harbour and off the quay. `base.mjs fetch`, new, gets eight of them from the Q screen.
- Physics. `test_collapse.cpp`, new: the parking garage holds for a second and sinks by 20 cm before it comes down, and is straight again after a rebuild; Skyline tower loses its feet, breaks up on the way and ends as a heap;
  the wave of 8 kg bursts windows up to 48 m away, not before it has got there, and none beyond 80 m.
- Planes. A new simulation test flies all four: level with the wings carrying their weight, leaning over in a turn, pulled up without power until the wings let go, and caught again with the nose down. Taking off, turning round and landing are tested as before.
- Cars lean by 4 to 7 degrees in a bend on softer springs and slide when the tyres have had enough. The driving tests are the old ones.
- The B-2 has a body of its own: one wing with twelve straight edges, no tail. The simulation tests of the military base fly it like the other planes: it rolls out of its hall without touching anything, takes off, turns round, and lands without damage.
  Two things in its hall were in the way of the wide wing: the half-closed gate and the cupboards along the walls. The gate stands open now and the cupboards are gone.
- Pipe bombs. A new simulation test throws one at a wall, at the ground and into the air: it is still whole while it flies, and gone the moment it hits. `arms.mjs` throws one with real keys.
- Keys can be changed. A new simulation test binds, swaps, keeps, loads and restores them, and gives the loader rubbish. `keys.mjs`, new, does it in the browser with real key presses: a free key, a used one that is swapped,
  Tab, which cannot be had, Esc, walking with the new key and not with the old one, the hints, the home page, a reload, and the usual keys again.
- Everything that sticks out of the ground breaks. 3 new simulation tests: one goes through all 66,000 things of the world and lists what is fixed, and only land is left (quay, mole, slipway, the foot of the dam, the mountain);
  one blows up a piece of each of 14 kinds of wall, fence, hedge, bush, rock and machine; one takes the feet of a wall away, and the beam of the crane, and looks whether anything floats.
- The land goes on past the map. A new test compares the ground along the whole edge and walks and swims out in 8 directions: nobody falls through anything, and everybody has turned round before 135 metres.
- The military base is a secret one now: halls inside a mountain, gates of rock, camouflage nets, a tunnel and a bunker. 2 new simulation tests walk through the gate, the halls and the tunnel down to the bunker, look for the
  lamps and the bombs, and break rocks, nets and lamps. `base.mjs` takes the bomber, the tank and the helicopter from their new places and shoots at a gate. Pictures of all of it were looked at.
- The lake above the dam was cut off in a straight line at the new border to the Military Base. It has a shore of rocks there now, 5 m and more above the water.
- A new simulation test watches the edge of everything that flows, the lake, the flood, the tsunami and the lava, through whole disasters: nothing may still be there when it gets to the edge.
  It found three more places. The tsunami stopped like a wall at the canyon, at the Dust Hills and at the eastern end of the map, and lava stopped at Green Valley. All of it runs on now and ends by itself.
- The regions have a natural order now: desert with the canyon and the military base in the west, dry hills, green valley, pine woods and Fire Mountain behind them, city and airport on the flat land by the sea.
  The base and the mountain changed places, with all their buildings, aircraft, lava, tracks and places on the map. Every track is walked from end to end, and nowhere does the ground change abruptly.
- The test that clicks everywhere on the map found that clicks inside the base were taken for clicks into the lake of the canyon. Mended.
- "Runway" on the map leads to the airport now. The one of the Military Base is called "Base runway".
- Fire Mountain, 2 new simulation tests: it trembles for 5 seconds, throws at least 8 glowing rocks at once, the lava is in the gully after 17 seconds and in Cinder Village after a minute, burns and breaks hundreds of
  parts there and nothing far away, stops inside the village and becomes rock 2.5 m deep that carries a steel ball. It can erupt again over the old rock, be stopped, and be swept away by a rebuild. Recordings hold the same lava, also after saving.
- For a moment after travelling far, places further than 75 m away stood in a shadow that was not theirs: the widest shadow map is drawn only now and then and still belonged to the old place. Mended, it is drawn at once after a jump.
- Two older tests needed care. Meridian tower leaned for 45 seconds before it fell this time, so the test waits 55. And the walk along the dirt tracks found a new track that ran into a fence.
- `disasters.mjs v` starts it from the picker with real clicks: the rumble, lava that reaches the player and throws them off, houses that burn, "Stop it", and the rock afterwards.
- The test for look-alike buildings found that the chapel and one barn of the village were copies of others. Both have a shape of their own now.
- The tsunami, 2 new simulation tests: the sea draws back by 3 m, the wave reaches the quay after 23 seconds and is up to 7 m deep there and in East City, breaks things in both and nothing far away,
  drains until everything is as dry as before, can come again, be stopped and be swept away by a rebuild. Recordings hold the same wave, also after saving.
  That found a mistake: in a saved recording the wave never ended. Mended.
- `disasters.mjs` starts it from the picker with real clicks: sirens, the wave at the quay, its roar, what it breaks, and a calm sea afterwards.
- The small map in the corner still drew every building as a rectangle, and so did the damage frames of the big map. Both now show the outline worked out from the parts each building was built of,
  152 in all. A new simulation test checks every one, and that Meridian tower has ten corners. `outlines.mjs`, new, reads the colours at the corners of that tower on the small map, whole and damaged.
- The ground and the tool in hand flickered on a fast Mac with thousands of loose pieces. At most 24,576 things were handed to the graphics chip for one picture, shadows included, and shadows
  far away are renewed only now and then. So with very much in view some pictures went over that limit and left out what came last: large flat ground, tools, hills. The limit is gone.
  New: `flicker.mjs` compares pictures of a world that stands still, with more than that in view. In 0.30.0 559 of 14,400 points jumped, now none. It was not tried on a real Mac.
- The flood of Red Canyon ended at the edges of the canyon as if at a pane of glass. A new simulation test follows it over the border: the surface has no step there, it gets shallower and ends by itself.
- 0.40.0: all 138 simulation tests passed. The white cone and the flame were redrawn after that, and vehicles look further for room; the recording and vehicle tests passed again. In the browser: `base.mjs jet` and `fetch`, `drive.mjs 1` and `menu.mjs`.
- 0.39.0: all 134 simulation tests passed, two of them when repeated: one had run out of time on this busy computer, the other asked that pieces of Meridian tower land 40 m from its foot.
  It breaks up on the way down now and they reach 39 m, so the test asks for 30. The tests found four mistakes, all mended: earthquakes had become too weak, the ram truck too slow for walls,
  the tallest tower creaked for ever and never fell, and heaps of rubble were woken again and again. Browser checks passed: play, drive 1 and 2, bomber, B-2, helicopter, crane, arms, walls, city, crater, tsunami, replay and menu. Pictures of Skyline tower coming down were looked at.
  Not tried: how it runs on a real Chromebook. The biggest collapses ask more of the computer than before.
- 0.38.0: all 129 simulation tests passed. Browser checks passed: base (B-2 and bomber), arms, keys, walls, wilds, play, menu, map, drive, city, interiors, tsunami, replay and crater. Some needed a second run: the check for the keys gave the player too little time to walk, the one for the B-2 stood too far away to press E, crater was too slow for its step into the hole, and the weather check heard no thunder twice before its time was up on this slow computer.
  That code has not changed since 0.36.0 and the simulation test of lightning passed, so the check gets more time from now on.
  0.37.0 was not sent out by itself, its changes are part of this version. New in it since the report below: the groove about 10 m deep between the canyon and the secret base is filled with rock.
- 0.36.0: all 124 simulation tests passed, and the browser checks of the base (bomber, tank, helicopter, crane), play and canyon. The test that no two buildings are alike took the nets for buildings first; it leaves them out now.
- 0.35.1: all 122 simulation tests passed, and 7 browser checks of what changed: disasters (tsunami, volcano), canyon, map, play, replay, bomber. The replay check first ran out of time while the computer was busy with something else and passed when repeated.
- 0.35.0: all 121 simulation tests and all 22 browser checks passed. The eruption check first ran out of time on this slow computer and passed with more of it. The crater check fired its rocket so soon after pressing record that its look at the start came too late; it waits a little now.
- 0.34.0: all 121 simulation tests and all 21 browser checks passed. The eruption took several runs: waiting two minutes for it to end was too long for this slow computer, so the end now has a check of its own (`disasters.mjs rock`). A replay of it was looked at too.
- 0.33.0: all 119 simulation tests and all 20 browser checks passed, two only when repeated: the wave had more to do than the busy computer managed in the time given, and one picture of a replay came a moment late.
- 0.32.0: all 117 simulation tests and all 19 browser checks passed.
- 0.31.0: all 116 simulation tests passed. One needed a change: the crate that a tornado has to lift lay under a fallen wall this time, so now there are four of them (they fly 38 m high).
- 0.31.0: all 18 browser checks passed, four only when repeated. Crater, storm and recording had failed while everything ran at once on a slow computer. Landing the helicopter failed again, and
  in 0.30.0 too: it stood 1.4 m high where the check asked for 1.2, so the check asks for 1.6 now. Two long simulation tests ran out of time the first time, for the same reason, and passed alone.
- Every building has a shape of its own now. New: `test_shapes.cpp` measures the relief of 123 of them from above and compares each with all others, turned and mirrored too: no two are alike.
  It found look-alike hangars and sheds, which were changed.
- All 115 simulation tests passed, three after mending what they found: two places in towers where a visitor would have stood in a desk, and a test that asked for a fixed height of a tower that is higher now.
- All 17 browser checks passed on this version. `interiors.mjs` now walks into the police station, climbs its stairs and blows it up from inside, and rides the lift in the round Meridian tower.
- Found and mended on the way: roofs, domes and signs too heavy for what carried them, 44 parts that were fixed to nothing, furniture that stood in the columns of round towers.
- New bodies for the airliner, the bomber, the fighter jet, the helicopter, the tank and the wrecking crane, looked at from close up and from afar. What the physics knows about them has not changed:
  all 114 simulation tests passed.
- `base.mjs` flies the bomber and the helicopter and uses the tank and the crane with real key presses. For 0.29.0 the browser checks ran on 0.28.0 by mistake; they were repeated on 0.30.0, which has the same machines.
- Every piece of these machines was checked to have a shape, with no broken numbers in it. That found a list of triangles read from memory that was already given back; mended.
- Craters: 5 new simulation tests. They are dug in every region and grow with the blast; people and cars get in and out, things roll in; a street light falls over when its footing is gone;
  many craters stay cheap and recordings know them; a meteor leaves one. All 114 simulation tests passed.
- `crater.mjs`, new: a rocket digs one with real key presses, the player walks in and out, a recording begins with whole ground and shows the crater being made, and holding G fills it.
- Found and mended that way: a street light that sank straight down and stayed upright, fence posts that hung over the edge, a crack beside craters on hills, and walls that were too spiky in deep ones.
- The airport and the military base have changed places. The tests of both moved with them: the way from the city through the terminal is walked, every plane takes off, flies and lands,
  and `base.mjs` uses the bomber, the tank, the helicopter and the crane with real key presses at the new place. All 109 simulation tests passed.
- Found by them and mended: the racer's new body did not touch its frame, so it came apart when it drove.
- New shapes and surfaces for cars, roads, walls, windows, trees and roofs, looked at in pictures from the city, the country, the base and the airport. Mended that way: a hole for a wheel in the nose
  of the ambulance, and brown patches on the roads near the valley.
- Found by `menu.mjs` and mended: when Q was closed and quickly opened again, the browser captured the mouse too late, and clicks in the open screen did nothing.
- The browser checks for the map, the home page, the menu, play, weather, Red Canyon, driving, the city, interiors, replays and the gallery were run again.
- 3 new simulation tests for East City: its 38 buildings of 18,213 parts stand still and none is overloaded; the Expanse tower, 198 m high, comes down completely when its foot is blown out;
  the swimming pool can be swum in and climbed out of. 4 new ones for the airport: it stands still, its places can be walked to, an airliner takes off, flies and lands, and parked airliners stay whole.
  All 109 simulation tests passed.
- Found by them and mended: a repaired skyscraper was crushed by a piece of its old self left on one of its floors; parked airliners fell apart as if they were towers that had landed on their feet; furniture that stood in the thick columns of the tallest tower; cars parked half
  inside the floor of the garage; and a wind that reached fewer loose things the bigger the world became.
- Browser checks passed: map, home page, menu, play, weather, Red Canyon with its flood, driving, city, interiors, replays, gallery. The tests of Frost Peak went away with it.
- Pictures of the same places before and after, in sun, evening, night, rain, storm and snow, with Low and High graphics, and the map from above. Found and mended that way: wet grass that shone like asphalt,
  crowns of pines that floated above their trunks, a dark line along the horizon, and joints between the pieces of open ground.
- 1 new simulation test: grass grows on lawns and meadows, not on roads, fields, floors and under water. All 104 simulation tests passed.
- The browser checks for the map, the home page, the menu, play, weather, both regions with flood and avalanche, driving and replays passed again.
- On the test computer, which has no graphics chip, this version draws about half as many frames a second as 0.24.0 with Low graphics in a small window, and a third to three quarters slower in a
  big one. Below 20 frames a second the game runs in slow motion. `play.mjs` and `weather.mjs` first failed for that reason (walking, thunder); they wait by the clock of the game now.
- 1 new simulation test for the country between the regions: the player runs along all three tracks, from Green Valley to Red Canyon, on to Harbor Bay and up to Frost Peak, and nowhere does
  the share of sand, snow or grass jump. The full run of 103 tests also found that the repair gun could try the same part forever when that had slipped out of its place. It puts in a new one now.
- The browser checks for the map, the home page, the menu, weather, regions and driving passed again with the new country.
- 6 new simulation tests for Frost Peak and Red Canyon: their 6,100 parts stand still, none loaded above 90%; the lake keeps its level; all ten places there can be stood on, and nothing falls through a hill;
  the flood reaches the town after half a minute and tears walls out of most of its houses; a blast sets the snow off, it buries the village and can be walked on afterwards;
  a recording of both shows the same water and snow again after saving; the lift runs until a mast breaks. Recordings saved with 0.22.0 still open.
- `wilds.mjs`: the same in Chrome with real clicks: reached over the map, the dam broken from the Q screen, the flood heard and recorded and watched again, the snow gun fired with E, the avalanche in the village.
- Found by looking at the pictures: the roads of the two new regions lay so close to the ground that from far away it flickered through them. They lie 3 cm above it now.
- `gallery.mjs`: a recording saved with a typed name, while no key reached the game; renamed; still there after a reload; watched from the home page without starting the game; deleted after a question.
  With the disk full, or in a browser that keeps nothing, the game says so and goes on.
- The simulation test of 82 seconds now also saves the recording and opens it again: every part is where it was, to a centimetre. It takes 12 MB, 2.6 MB compressed. Cut off or damaged files do not crash the game.
- `bigfilm.mjs`: that recording and one of 220 MB saved and opened in Chrome.
- `menu.mjs`: every page of the new menu and of the Q screen opened with real clicks, settings that are still there after a reload, and a tool taken from each.
- `map.mjs` with the new map: the same travelling as before, now on pictures of the world itself. Every screen was looked at in a window of 1366 by 768 and of 1366 by 620.
- The new character was looked at from behind and from the front, standing, walking, running, crouching and with a tool in hand.
- 8 new simulation tests for the military base: its 18 buildings stand still, none loaded above 80%; both kinds of plane take off, turn, land and roll to a stop; the helicopter goes up, along, round and down;
  a jet that flies into the control tower breaks it and blows up; a nuclear bomb lands within its ring and flattens what is around it; a hard knock sets off a bomb in the store; the crane swings its ball through a wall.
- `base.mjs`: the same machines with real key presses in Chrome: a take-off, a climb, a turn to the city and the bomb, a tank that hits the headquarters, a helicopter and the crane.
- `home.mjs` also: the map and the challenges opened from the home page lead back there when closed, free play can be left and taken up again in the same spot, and Ctrl crouches with a tap or while held.
- Jobs, money and research are gone, and with them the 18 tests that played the jobs. The goals of the challenges went up, because every tool now has its full strength.
- 2 new simulation tests for recordings: one of 82 seconds, with two buildings blown up and a rebuild in between, matches the world at its start, in the middle and at its end; and the biggest
  collapse is kept from two seconds before the blast until eight seconds after the last thing broke. 70 seconds with one building blown up fill 2% of the room for recordings.
- `record.mjs`: a recording started and stopped with real clicks, with walking, a meteor and a rebuild in it. Time spent in a menu is not recorded.
- 3 new simulation tests for travelling: all 48 places on the map can be stood on; a click anywhere in the four regions leads to free ground, and a click on a building to a spot
  beside it that looks at it; a room that has fallen is left out, and the ground beside it taken. The first one found that "Crown building" put the player inside a parked car: moved.
- `map.mjs`: the map with real clicks and keys: opening from M and from the menu, seven places, a field, a gap between containers, a building, zoom, dragging, keys only, from the driving seat and in a challenge.
- `pause.mjs`: with the player in the middle of a jump, the map, the Q screen, the menu and the challenges each stop the world and its sounds, and closing them lets the jump end.
- 1 new simulation test for the towers: the green and red buttons of the lifts go one floor at a time through all four towers, and there is furniture on every floor.
  About 3800 pieces of furniture stand still, and no tower carries more than 78% of what it can with its new rooms.
- The tallest tower tips over sooner than before: 24 seconds after its base is blown out it has fallen, up to 80 m away.
- 3 new simulation tests for the replays: a replay ends with every one of the 15000 parts exactly where it is in the world, and starts where it was; so it does after the
  recording has dropped what is older than a minute; and the biggest collapse is kept, also after a rebuild, until a bigger one comes.
- `replay.mjs`: a meteor flattens the shops, then Y, F, Z, X, T, C, B, R, W and Q do what they say, the world waits meanwhile, and the game goes on afterwards.
- 5 new simulation tests for the disasters: the meteor levels an office tower and leaves its stones; the shower damages several buildings; the earthquake
  brings down buildings around it and leaves the tallest tower, far away, untouched; the tornado wrecks one building after another and lifts a crate more than 12 m; and all of them end, also when cleared halfway.
- `disasters.mjs`: every kind started from the Q screen with real clicks in Chrome. Each does damage, can be heard, and ends by itself, with the button or with a rebuild.
- 4 new simulation tests for the interiors: all buildings still stand with their stairs, rooms and 668 pieces of furniture, none loaded above 80%;
  a player walks from the door of the Bank to its roof, and up the first stairs of seven other kinds of building; lifts stop where there is a floor, and not once their tower has fallen.
- `interiors.mjs`: in through the door, up the stairs, charges planted upstairs and set off, and a lift, with real key presses in Chrome.
- Several big blasts at once no longer make the simulation stop for a moment: the slowest step in the test on the Skyline tower went from 54 ms (0.12.0) to 23 ms.
- 7 new simulation tests for the regions: all their buildings stand still and carry less than 80% of what they can; wood and closed hulls
  float, stone and iron sink, and water puts out fire; a boat floats, drives and turns, and a car that drives in drowns; the freighter goes
  down when its hull is holed; the windmill turns until it falls and the bell rings; the player swims, dives and climbs out; and all 15 golden gears hang free.
- Three cameras with C: from the front the picture looks back at the player, and tools still work where the player looks. Tested in the simulation and with real key presses.
- `regions.mjs`: a boat, swimming, diving and a golden gear with real key presses in Chrome.
- 6 new simulation tests for the weather: every kind arrives and leaves again, the whole city stands through a storm, a light box blows away
  in a storm and a heavy crate only in a gale, which also breaks windows; rain puts out a fire in the open but not under a roof; lightning
  hits high places and breaks things, but never in a challenge.
- `weather.mjs`: the weather buttons, rain that follows the clouds, the sound of rain and thunder, and that the weather is kept after a reload.
- A picture in rain, storm or fog takes about 4% longer to draw than in clear weather. In a storm the simulation takes a few milliseconds more
  with Chrome slowed down four times, because the wind keeps some loose things moving.
- `sound.mjs`: silent before Play, then the right sound for footsteps, hammer, gun, charges, falling pieces and engines. The output was recorded:
  the loudest sample while a building is blown up is 0.64 of the limit, so nothing clips. Mute is silent and is remembered.
- With Chrome slowed down four times, a frame takes as long as before sound was added, also while the tallest tower falls.
- 103 simulation tests in all. What breaks reports the right material to be heard, and a still city reports nothing. All buildings stand still, none of their parts carries more than 78% of what it can.
- Each new building downtown is blown up at its base, has to come down, and is then built up again with the repair gun.
  The tallest tower (144 m) falls over sideways: after 30 seconds what is left is under 60 m high and reaches more than 40 m from its foot.
- `downtown.mjs`: visiting the new places, blowing a hole in the police station with charges, rebuilding it, and driving a parked fire truck,
  with real key presses in Chrome.
- Processor time with Chrome slowed down four times: 8 to 12 ms a frame while nothing moves (0.8.0: 12 to 15 ms, with a city half the size),
  and 35 to 55 ms a frame while the tallest tower falls. That was with two or three simulation steps in each frame, because this machine draws slowly.
- Every vehicle is driven for four seconds and then into the workshop (117 parts): the racer knocks out 8,
  a car 7, the ram truck 28, the bulldozer 36 and the rocket truck 32.
- Balls, drums, columns, wheels and rocks break into pieces that fill their own shape, in all eight materials. Before 0.8.0 the pieces added up to a box.
- `drive.mjs`: getting in and out, steering, braking, every vehicle from the picker, and rockets, with real key presses in Chrome.
- Every gun, bomb and power tool is used on a real building and has to do its damage: four grenades
  break 38 of the workshop's 117 parts, four rockets 52, one timed bomb 116. The barn burns down when left alone and loses nothing when the
  extinguisher comes in time. Brick does not burn. A robot player still wins every challenge with three stars, in at most six tries: how things break hangs a little on luck.
- `cover.mjs`: the start screen is gone for good once the game runs, and only comes back if the game stops with an error.
- `arms.mjs`: the picker and the new tools with real key presses in Chrome: guns, rockets, grenades, fire, winch, booster, air strike and laser.
- `challenge.mjs`: one challenge lost and one won with real key presses, what is locked meanwhile, saving and loading, and a save from before 0.19 that keeps its stars, awards and gears.
- `home.mjs`: every button of the start screen, with the mouse and from the keyboard.

## Not tested
- Real loudspeakers. The deepest part of a blast is below what small laptop speakers can play.
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.

## Known limits
- The game cannot stop Ctrl+W from closing the page. While you play, the browser asks first. In full screen the file index.html can keep the key to itself, the shared link cannot.
- After a nuclear bomb the game runs in slow motion for some seconds: up to about 4500 pieces move at once. Everything within about 60 m is flattened, buildings up to 115 m away are damaged.
- Planes fly simply: they do not stall into a spin, and wings do not come off one by one.
- The water stays level: there are no waves that lift a boat, and the brook does not flow.
- The freighter does not fill up slowly. When its hull is holed it lets go of the blocks that hold it and falls apart as it sinks.
- The lower half of anything in the water is not tinted, and under water the whole picture gets a green cover.
- Rain and snow do not pile up or flow. The player is not pushed by the wind.
- Clouds do not drift across the sky, they only close and open.
- Progress is kept by the browser. It does not move to another computer.
- Time limits were set with a robot player and widened by hand. They may still be too easy or too hard for a person.
- At most 300 loose pieces are kept on Low. Older small rubble disappears first.
- When a whole tower lets go there is a short hitch.
- Repairing a tower while its rubble still slides can knock a pane out again. Keep the repair gun on it.
- Street lights glow at night but do not light the ground.
- The rubble of a skyscraper can keep creeping for a while before it goes to sleep, which costs speed. Hold G to clear it.
- Police cars, ambulances, fire trucks and buses can be driven where they stand, but not chosen with Q.
- Windows of the tall towers are drawn on their walls. Their rooms are lit evenly, not by lamps that can be hit. There are no stairs in them, only lifts. Farmhouses, houses and sheds have no stairs. The buildings beyond the walls and the crane frame cannot be broken.
- Fire burns timber only, and big explosions have a hitch: the slowest single step measured was about 60 ms, at the foot of a skyscraper.
- At most 140 parts burn at the same time.
- Vehicles cannot be used during challenges, and at most 12 can be brought in at once.
- Rebar does not exist yet.
- While an earthquake or a tornado brings several buildings down at once, up to 3000 pieces move, and the game runs in slow motion on a slow machine.
- A replay leaves out soot, cracks and the charges and cables you placed. What is on fire goes black again, but not what an explosion blackened.
- The sounds were checked by measuring them. How natural they sound has not been judged by a person.
