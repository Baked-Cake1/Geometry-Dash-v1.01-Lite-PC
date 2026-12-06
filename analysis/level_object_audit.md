# Built-in level string and object-ID audit

Audit input: the ten NUL-delimited strings extracted from this APK's `lib/armeabi/libgame.so`; counts below were recomputed from each semicolon-separated record. For level-data offsets and the extraction procedure, see `embedded_level_data.md`. `kS*` and `kA*` are kept as settings keys and are not counted as gameplay object IDs.

## Level-header and lookup audit

`LevelTools::getLevel(int)` is at Thumb `0x0013da58`. The switch table dispatches level IDs 1–10 to case blocks that construct `GJGameLevel` serialized strings from PC-relative literals. The default path for IDs above 10 and the index-0 case both call `getLevel(1)`. Traced string pointers and the audio indices passed by each case yield:

| Level ID | Title | String VMA / file offset | Settings header | Audio index | `getAudioFileName` | APK file present? |
|---:|---|---:|---|---:|---|---|
| 1 | Stereo Madness | `0x317a4c` | `kA1=0` | 0 | `StereoMadness.mp3` | yes |
| 2 | Back On Track | `0x32030c` | `kA1=1` | 1 | `BackOnTrack.mp3` | no |
| 3 | Polargeist | `0x326a50` | `kA1=2` | 2 | `Polargeist.mp3` | no |
| 4 | Dry Out | `0x32cffc` | `kA1=3` | 3 | `DryOut.mp3` | no |
| 5 | Base After Base | `0x333d50` | `kA1=4` | 4 | `BaseAfterBase.mp3` | no |
| 6 | Cant Let Go | `0x33d380` | `kA1=5` | 5 | `CantLetGo.mp3` | no |
| 7 | Jumper | `0x344e3c` | `kA1=6` | 6 | `Jumper.mp3` | no |
| 8 | Time Machine | `0x351a2c` | `kA1=7` | 7 | `TimeMachine.mp3` | no |
| 9 | Cycles | `0x36234c` | `kA1=8` | 8 | `Cycles.mp3` | no |
| 10 | xStep | `0x369c3c` | no settings record | 9 | `xStep.mp3` | no |

The tenth association is now **directly confirmed**, not sequence-only: `getLevel(10)` dispatches to `0x13da82`; its literal load at `0x13da84` resolves through the `add r1, pc` at `0x13da8e` to `0x369c3c`. That case requests audio/title index 9. `getAudioFileName(9)` returns `xStep.mp3`. The record itself has no `kA*` header. This replaces the earlier sequence-based candidate note.

The only serialized `kA*` field present is `kA1`: exactly once in each of levels 1–9, with values 0 through 8. No other `kA*` key occurs. The settings-only headers contain `kS1` through `kS6`, exactly once each in those same nine levels; level 10 has no settings header. The raw source values are:

| Level | `kS1,kS2,kS3,kS4,kS5,kS6` | `kA1` |
|---:|---|---:|
| 1 | `40,62,255,0,19,200` | 0 |
| 2 | `255,4,181,226,0,138` | 1 |
| 3 | `6,255,0,7,163,0` | 2 |
| 4 | `255,40,79,255,0,51` | 3 |
| 5 | `40,125,255,0,102,255` | 4 |
| 6 | `213,0,238,157,0,163` | 5 |
| 7 | `149,26,255,112,0,200` | 6 |
| 8 | `117,247,0,49,144,0` | 7 |
| 9 | `102,0,99,191,0,255` | 8 |
| 10 | no settings record | — |

`LevelSettingsObject::objectFromString` groups each consecutive RGB triple and calls the `setStartBGColor` vtable slot (`0x12c`) for `kS1`–`kS3`, then the `setStartGColor` slot (`0x134`) for `kS4`–`kS6`; both slots resolve in the class vtable to the named setters, which store three bytes. `kA1` goes to `setAudioTrack(int)` and the audio lookup. These are therefore proven start-background RGB, start-ground RGB, and audio-track semantics, not assignments based on color appearance. Core exposes the typed fields and the optional desktop scene applies the start colors and resolves the selected built-in track. Level 1 is BG `[40,62,255]`, ground `[0,19,200]`, track 0.

Native audio names are mapped for indices 0–9 in `LevelTools::getAudioFileName`. APK audio inventory contains `StereoMadness.mp3`, `StayInsideMe.mp3`, and `menuLoop.mp3`, but not the nine built-in tracks at indices 1–9. The other two present MP3s are not returned as the selected built-in track for levels 2–10. The desktop now selects an available requested track, else `menuLoop.mp3`, else silence; the core selection helper has regressions for all three outcomes.

## Serialized property-key inventory

Object records are those with numeric key `1`; settings records using `kS1` are excluded from the object-ID counts. There are **18,736 positioned object records** and nine settings-only records, for 18,745 records total. No numeric property key above 10 and no other named setting key was found.

| Key | Occurrences | Distinct values | Recovered meaning / core support |
|---:|---:|---:|---|
| `1` | 18,736 | 37 IDs | Object/frame ID; retained as `object_id`; exact recovered frame name now exposed by `frameNameForObjectId` |
| `2` | 18,736 | 1,741 | X position; finite float in core (native parser uses integer conversion) |
| `3` | 18,736 | 222 | Y position; finite float in core (native parser uses integer conversion) |
| `4` | 171 | 1 (`1`) | Flip X; typed bool |
| `5` | 2,580 | 1 (`1`) | Flip Y; typed bool |
| `6` | 1,604 | 6 (`-270,-180,-90,90,180,270`) | Rotation degrees; typed integer |
| `7` | 169 | 84 | Tint red byte; typed when keys 7/8/9 all occur |
| `8` | 169 | 67 | Tint green byte; typed when keys 7/8/9 all occur |
| `9` | 169 | 93 | Tint blue byte; typed when keys 7/8/9 all occur |
| `10` | 169 | 15 (`0.0,0.2,0.3,0.5,0.6,1.0,1.5,2.0,2.1,4.0,4.9,5.0,5.1,6.0,10.0`) | Tint duration; typed finite float |
| `kS1`–`kS6` | 9 each | 7/8/6/8/5/6 | `kS1`–`kS3` are start-background RGB bytes; `kS4`–`kS6` are start-ground RGB bytes; raw fields preserved |
| `kA1` | 9 | 9 (`0`–`8`) | Audio index in level settings; raw value preserved and catalog mapping confirmed |

## Every observed numeric object ID

All 37 IDs observed in these streams have a `keyToFrame` mapping. The table cross-references `GameObject::customSetup` native type stores and `PlayLayer::checkCollisions` dispatch. Codes 0 and 7 for the former 16 gaps are now resolved from the shared fallback: it compares the stored mapped frame key with the six-byte prefix `edit_e`, stores type 0 for that family, and type 7 otherwise. The type code is proven; no general collision meaning is assigned to type 0, and type-7 landing/death behavior remains only partially traced. A dash now means the setup code remains unresolved (e.g. unobserved ID 14), not “custom.” Core exposes mapped native types, exact frame keys, and typed placement data. The recovered setup path checks `getShouldSpawn()` before adding regular objects to the spawn source collection; IDs 29/30/32/33 retain the initialized false flag, so none enter the pending trigger queue through that path. Their `triggerObject` switch effects remain conditional, not active behaviors. The generated EndPortal is a separate, explicitly inserted source-list member and reaches its override through reset-time queue reconstruction and spawn-X dispatch; details and the still-unmapped desktop coordinate are in `mechanics_notes.md`.

| ID | Count | Frame key (`_001.png` omitted) | Native type | Direct dispatch route / core route |
|---:|---:|---|---:|---|
| 1 | 1,874 | `square_01` | 7 | `collidedWithObject` |
| 2 | 1,321 | `square_02` | 7 | `collidedWithObject` |
| 3 | 425 | `square_03` | 7 | `collidedWithObject` |
| 4 | 47 | `square_04` | 7 | `collidedWithObject` |
| 5 | 2,956 | `square_05` | 7 | `collidedWithObject` |
| 6 | 374 | `square_06` | 7 | `collidedWithObject` |
| 7 | 1,840 | `square_07` | 7 | `collidedWithObject` |
| 8 | 2,210 | `spike_01` | 2 | special candidate list; regular-rect overlap → `destroyPlayer` |
| 9 | 3,881 | `pit_01` | 2 | special candidate list; regular-rect overlap → `destroyPlayer` |
| 10 | 17 | `portal_01_front` | 4 | `flipGravity(false)` |
| 11 | 18 | `portal_02_front` | 3 | `flipGravity(true)` |
| 12 | 10 | `portal_03_front` | 6 | exit fly/roll modes |
| 13 | 12 | `portal_04_front` | 5 | fly-mode portal |
| 15 | 35 | `rod_01` | 7 | `collidedWithObject` |
| 16 | 305 | `rod_02` | 7 | `collidedWithObject` |
| 17 | 209 | `rod_03` | 7 | `collidedWithObject` |
| 18 | 288 | `d_spikes_01` | 7 | `collidedWithObject` |
| 19 | 250 | `d_spikes_02` | 7 | `collidedWithObject` |
| 20 | 226 | `d_spikes_03` | 7 | `collidedWithObject` |
| 21 | 109 | `d_spikes_04` | 7 | `collidedWithObject` |
| 22 | 5 | `edit_eeNone` | 0 | `edit_e` setup fallback; dispatcher semantics unresolved |
| 23 | 20 | `edit_eeFB` | 0 | `edit_e` setup fallback; dispatcher semantics unresolved |
| 24 | 3 | `edit_eeFT` | 0 | `edit_e` setup fallback; dispatcher semantics unresolved |
| 26 | 4 | `edit_eeFR` | 0 | `edit_e` setup fallback; dispatcher semantics unresolved |
| 27 | 16 | `edit_eeSU` | 0 | `edit_e` setup fallback; dispatcher semantics unresolved |
| 29 | 98 | `edit_eTintBG` | 0 | `getShouldSpawn` remains false on the recovered setup path, so it is not inserted into the pending queue; base trigger tint case is conditional and not reached by this queue |
| 30 | 71 | `edit_eTintG` | 0 | `getShouldSpawn` remains false on the recovered setup path, so it is not inserted into the pending queue; base trigger tint case is conditional and not reached by this queue |
| 32 | 3 | `edit_eGhostE` | 0 | `getShouldSpawn` remains false on the recovered setup path, so it is not inserted into the pending queue; base trigger calls `toggleGhostEffect(1)` only if entered with gate set |
| 33 | 4 | `edit_eGhostD` | 0 | `getShouldSpawn` remains false on the recovered setup path, so it is not inserted into the pending queue; base trigger calls `toggleGhostEffect(0)` only if entered with gate set |
| 35 | 73 | `bump_01` | 9 | `propellPlayer` |
| 36 | 105 | `ring_01` | 10 | `ringJump` |
| 39 | 684 | `spike_02` | 2 | special candidate list; regular-rect overlap → `destroyPlayer` |
| 40 | 749 | `plank_01` | 7 | `collidedWithObject` |
| 41 | 487 | `chain_01` | 7 | `collidedWithObject` |
| 45 | 3 | `portal_05_front` | 11 | layer flip on |
| 46 | 3 | `portal_06_front` | 12 | layer flip off |
| 47 | 1 | `portal_07_front` | 13 | roll-mode portal |

The four frame-switch fallback IDs (14, 37, 38, 44) do not appear in these streams; 37/38/44 nevertheless have direct `customSetup` type writes, while ID 14 has no mapped frame key and remains unresolved. The shared fallback also confirms code 0 for `edit_e*` frames (including 42/43, not observed) and code 7 for other frame strings. The complete frame/type switches and branch evidence are in `mechanics_notes.md`; type-0 dispatcher semantics, exact type-7 landing/death behavior, and the exhaustive collision classifier remain unresolved.

## Generated EndPortal position and spawn threshold (runtime ID unresolved)

`PlayLayer::init()` initializes the layer float at `+0x1dc` to zero. In `createObjectsFromSetup()`, the object loop invokes the GameObject vtable slot `+0x220`, which resolves through the GameObject vtable to `GameObject::getStartPos()`, and compares the returned `CCPoint.x` at `+0x18` with this running value, storing the candidate when greater. Name this running maximum `M`. `GameObject::objectFromString()` parses serialized keys `2`/`3` as floats, builds a `CCPoint`, and calls vtable slot `+0x1d4`, which resolves to `GameObject::setStartPos()`; that method writes the embedded start-position point at `GameObject+0x2c8`. Thus for parsed positioned GameObjects on this setup path, M is the maximum serialized key-2 X (not an object-rectangle extent). The generated EndPortal's position X is then selected using `D`, a float returned by `CCEGLViewProtocol::getScreenRight()` on the director's OpenGL view (`CCDirector::sharedDirector()+0x30`, vtable slot `+0x4c`, getter field `+0xec`):

- If `D + 300.0f < M + 340.0f`, portal X is `M + 340.0f`, so `calculateSpawnXPos()` stores `M + 40.0f`.
- Otherwise, portal X is `D + 300.0f`, so `calculateSpawnXPos()` stores `D`.

Together these are `portalX = max(M + 340.0f, D + 300.0f)` and `spawnX = max(M + 40.0f, D)`.

The setup constructs the portal position with Y `225.0f`. `checkSpawnObjects()` invokes the pending object's virtual `triggerObject` slot only when `spawnX < currentX` (strict comparison). The pending getter at vtable slot `+0x25c` is `GameObject::getSpawnXPos()` (confirmed against GameObject and EndPortal vtable entries); it reads the stored spawn-X value at object offset `+0x300`. `currentX` is `+0x18` of the `CCPoint` returned by `CCNode::getPosition()` on the object at `PlayLayer+0x22c`. `PlayLayer::init()` stores the return value from `PlayerObject::create(...)` at `+0x22c`, identifying this node as the PlayerObject. Thus the native checker compares a pending GameObject spawn-X with the player's Cocos position X. The comparison is direct, but parent transforms/scrolling and how this position progresses relative to desktop `worldDistance` remain unresolved.

Cocos layout evidence establishes `CCPoint` X/Y at `+0x18/+0x1c` and `CCRect` origin X/Y at `+0x30/+0x34`, width/height at `+0x50/+0x54`; `CCRectGetMaxX` uses origin X plus width. That rectangle layout does not define `M`: the call producing M is instead resolved as `GameObject::getStartPos()`, so M is serialized start-position X as described above. Likewise D is directly resolved to the named Cocos `CCEGLViewProtocol::getScreenRight()` getter; its exact value depends on view setup/design-resolution configuration.

`CCNode::getPosition()` returns the stored point at `this+0x2c`, with X at `+0x18` within that point (`CCNode+0x44`). It does not apply `nodeToParentTransform()` or `nodeToWorldTransform()`. Thus checker currentX is specifically the PlayerObject's parent-local Cocos position X; the PlayerObject parent and composed transform are not established here. `PlayerObject::update(float)` forms a new point by integrating X with the double velocity at `PlayerObject+0x340` and Y with the double at `+0x370`, multiplied by the incoming delta, then calls `PlayerObject::setPosition()`. Initialization writes about `5.7700019` to the horizontal velocity field, and `speedUp`/`speedDown` mutate that same field. The native value's wall-clock rate is still unknown because the update delta's scheduling/normalization and any speed-state effects are not fully linked to this call path. `PlayLayer::updateCamera()` reads the PlayerObject position and view bounds and performs position-setting operations on layer-held nodes, but the parent/layer hierarchy connecting those transforms to the PlayerObject was not resolved. Accordingly we cannot identify currentX as serialized-world X, camera-shifted world X, or screen X beyond its proven parent-local Cocos meaning; its relation to desktop `worldDistance` and its 220-units/second rate remains open. A follow-up confirms `PlayLayer::init()` stores the PlayerObject at `+0x22c` and that its vtable contains `update(float)`, but this does not prove its parent or scheduler registration. A direct-call cross-reference found no direct `bl` to `PlayerObject::update(float)` and no PlayerObject-specific scheduler registration. A later register-provenanced pass identifies an indirect virtual call in `PlayLayer::update()` at `0x1387b2–0x1387ba`: the receiver is loaded from `PlayLayer+0x22c`, and the call targets PlayerObject vtable slot `+0x10` with `r1=r6`. `PlayLayer::update()` also directly calls `PlayerObject::updateShipRotation(float)`, and `PlayLayer::startGame()` schedules its own `this`. The PlayLayer scene's `addChild` attaches the PlayLayer to the scene, not the PlayerObject. The actual PlayerObject parent remains unestablished; do not assign the PlayLayer update's other 60× normalization to the PlayerObject call without completing the dt dataflow. See `mechanics_notes.md` for the follow-up trace result.

For a comparative desktop baseline only, the scene uses max positioned serialized X as `m_levelLength` and increments `m_worldDistance` by `220.0f * delta_seconds`, clamped to the length; this implies a desktop clamp time of `m_levelLength/220` seconds under constant updates, not a recovered native rate. The ten extracted stream max positioned X values are Stereo Madness 26384, Back On Track 25005, Polargeist 27645, Dry Out 24907, Base After Base 25665, Can't Let Go 24707, Jumper 26527, Time Machine 29475, Cycles 19065, and Xstep 6015. Native scrolling speed and comparable extent/current-X are not established, so no rate or scale comparison is justified. Do not add completion wiring from the formula alone. The EndPortal serialized/runtime ID also remains unknown.

### PlayerObject attachment/update evidence addendum (2026-12-05)

The four PlayerObject-vtable slots have now been resolved from the ARM library: `+0x134` → `PlayerObject::setColor(_ccColor3B const&)`; `+0x130` → inherited `CCSprite::getColor()`; `+0x188` → inherited `CCSprite::setTextureRect(CCRect const&)`; and `+0xf0` → inherited `CCSprite::addChild(CCNode*, int)`. The `PlayLayer::init()` call near `0x139fe4` sets player color from `GameManager::colorForIdx`; the `createObjectsFromSetup()` call near `0x138da8` gets player color for the EndPortal color-update path. In `PlayerObject::init()`, `+0x188` sets the player's sprite texture rectangle and `+0xf0` adds child sprites/nodes to the PlayerObject. That is not evidence that PlayerObject itself has a parent. `PlayerObject::create(int, CCLayer*)` passes its layer argument through to `init`; PlayLayer supplies null. No proven addChild(PlayerObject) or parent-setter call was established, so actual runtime parentage and composed transforms remain unknown.

`PlayerObject::update(float)` is vtable slot `+0x10`. A symbol-wide direct-call scan found no direct caller and no PlayerObject-specific `CCNode::scheduleUpdate()` registration. The `scheduleUpdate()` direct-call sites are `PlayLayer::startGame()`, `MenuGameLayer::init()`, and Cocos `CCMotionStreak::initWithFade()`; only the first two are game-level and neither proves PlayerObject scheduling. `PlayLayer::update()` calls `PlayerObject::updateShipRotation(float)`, not the `update(float)` override. An indirect/helper-mediated update route remains possible but unproven.

General Cocos timing is established: the director calculates elapsed-time delta (clamps it nonnegative and can zero a frame) then passes it to the scheduler; scheduler time scale may further scale dt before virtual update dispatch to registered targets. This is not proof PlayerObject is such a target or receives that dt. Actual PlayerObject update path/delta scaling, parent/world transform, and correspondence to serialized X or desktop `worldDistance` remain unestablished. Keep completion unmodeled and do not compare native with the desktop 220-units/second baseline until those links are proven.

### Gameplay PlayerObject pointer-use cross-reference (2026-12-05)

`PlayerObject::create` has three direct callers in the ARM binary: `PlayLayer::init`, `MenuGameLayer::init`, and `GJGarageLayer::init`. PlayLayer passes null as the `CCLayer*` argument and stores the result at `+0x22c`; MenuGameLayer and GJGarageLayer pass their own layers and then explicitly call their own `addChild(player, 0)`. The latter are distinct menu/garage instances and do not prove attachment of PlayLayer's player. The PlayLayer pointer is subsequently used in setup/color retrieval, reset/checkpoint and mode operations, collision checks, spawn threshold checking, `update`, `updateCamera`, and effects/completion presentation. No gameplay `addChild(PlayerObject)` or parent setter was identified in these field-use paths. There is no `PlayLayer::setupLevel` function symbol; setup is performed by `PlayLayer::init()` and `createObjectsFromSetup()`.

For update, `PlayerObject::update(float)` is vtable slot `+0x10`. There is no direct `bl` call or PlayerObject scheduler registration, but the later indirect-call trace resolves the actual callsite in `PlayLayer::update()` at `0x1387b2–0x1387ba`: `r7` holds field offset `0x22c`, `r0=[r4+r7]` loads the stored PlayerObject, and the virtual call through its vtable `+0x10` receives `r1=r6`. This is a conditional per-loop update route after `PlayLayer::startGame()` schedules PlayLayer; `updateShipRotation(float)` is a separate method call. Direct `CCNode::scheduleUpdate()` xrefs remain PlayLayer::startGame, MenuGameLayer::init, and Cocos `CCMotionStreak::initWithFade`; none registers the gameplay PlayerObject directly. Runtime parentage and full delta/time scaling remain unresolved; because parentage is unproven, composed transforms and comparison to the listed serialized maxima or desktop 220-units/second `worldDistance` are not established. Keep completion unmodeled.

### Indirect/helper-mediated pointer audit (2026-12-05)

The PlayLayer `getPlayer()` accessor simply returns the pointer at `this+0x22c`; no direct callers were found. A field-use review across PlayLayer's setup/init, reset, update, camera, collision, checkpoint, mode, spawn, death, and completion/presentation routines found reads and calls for state, color, position, and gameplay operations but no established `addChild(PlayerObject)` or parent-setter edge. The PlayLayer-level `addChild` calls found in initialization/effect paths use other nodes; PlayerObject's own inherited `addChild` slot `+0xf0` attaches children to that object. The gameplay create call uses a null layer argument. Other PlayerObject creation-and-attachment callsites belong to MenuGameLayer/GJGarageLayer instances. This is not proof the gameplay PlayerObject has no parent: any hidden/indirect runtime edge remains unverified.

A later receiver-provenanced pass corrected the update-path conclusion: in `PlayLayer::update()` at `0x1387b2–0x1387ba`, `r7` remains `0x22c`, so `r0 = [r4+r7]` loads the stored PlayerObject; the code then dispatches its vtable byte slot `+0x10` through `blx r3`. The PlayerObject vtable resolves that slot to `PlayerObject::update(float)`. `r1` is loaded from `r6` immediately before the call. This is a conditional per-loop gameplay update route reached through the scheduled PlayLayer update, not an independent PlayerObject scheduler registration. Other `+0x10` calls in PlayLayer update do use array elements, but this one specifically uses the PlayerObject field. `updateShipRotation(float)` is a separate direct call in the same method.

The caller and slot are now established, but the PlayerObject's runtime parent is not. PlayLayer creates it with a null layer argument, and no gameplay `addChild(PlayerObject)` or parent-setter edge was proven in the inspected field/helper paths. Because parentage remains unproven, the actual received time scaling and composed parent/camera transform have not been fully traced or compared with serialized X or desktop `worldDistance`. Completion remains unmodeled.

### Parent-edge cross-reference refresh (2026-12-05)

A fresh review of PlayLayer field accesses and child-add candidates found no established gameplay edge parenting the object at `PlayLayer+0x22c`. In `PlayLayer::init()`, the `+0xf0` addChild call at `0x13994e` precedes PlayerObject creation; the later `+0xf0` call at `0x13a1ac` adds an `AudioEffectsLayer` result under a different PlayLayer-held layer. The gameplay `PlayerObject::create` call passes null for its `CCLayer*` argument. Direct call xrefs to `CCNode::getParent()` and `setParent()` were not found. These negatives do not prove the runtime parent is null, so parentage stays unknown.

The conditional update dispatch remains positively established at `PlayLayer::update()` `0x1387b2–0x1387ba` (receiver from `PlayLayer+0x22c`, slot `+0x10`, `r1=r6`). Since the parent link is still missing, detailed `r6` scaling/timebase, composed transforms, and comparison with serialized X/desktop `worldDistance` remain unmodeled. Completion stays unmodeled.

### Parent getter/setter and late-path probe (2026-12-05)

The PlayerObject vtable resolves `CCNode::getParent()` at `+0x8c` and `CCNode::setParent(CCNode*)` at `+0x90`; the child-add overloads are at `+0xec/+0xf0/+0xf4`. No call through the player get/set-parent slots or direct named get/set-parent xref was identified in the PlayLayer field-use, reset, setup, update, camera, or PlayerObject init/create paths. In PlayLayer init, the `+0xf0` call before PlayerObject creation attaches a different earlier-created node; the later `+0xf0` call at `0x13a1ac` receives a separate PlayLayer-held layer and an AudioEffectsLayer result. This does not prove there is no hidden runtime edge, so actual gameplay parentage stays unknown.

The update callsite remains established (`PlayLayer::update()` → PlayerObject vtable `+0x10`, argument register `r1=r6`). Since parentage is not proven, detailed `r6` scaling, parent/camera transform composition, and serialized/desktop coordinate-rate comparison remain deferred; completion remains unmodeled.

### Final helper/runtime parentage check (2026-12-05)

The last static pass disassembled PlayerObject `create`, `init`, and `update` and rechecked PlayLayer initialization/setup/reset/update/camera plus the known uses of `PlayLayer+0x22c`. `create` forwards the caller's `CCLayer*` to `init`; the gameplay call passes null. The PlayerObject vtable resolves `getParent`/`setParent` to inherited `CCNode` slots `+0x8c/+0x90`, but no gameplay call through those slots or helper path attaching the stored player was established. PlayerObject's own `addChild` calls attach its sprite/node children. The known PlayLayer child-add sites use other nodes. Thus gameplay parentage remains unknown (not null); static disassembly does not expose a runtime scene capture.

The conditional `PlayLayer::update()` dispatch through player vtable `+0x10` with `r1=r6` remains proven. With parentage unknown, effective delta scaling, composed transforms, and comparison against serialized X and desktop `worldDistance` are not established. Completion stays unmodeled; EndPortal ID, Type 0 activation/gate-marker distinctions, and jump/collision physics remain open.

### Runtime scene evidence check (2026-12-05)

No native runtime scene capture or scene-graph dump is available in the checkout, and the reviewed static helper/field-use paths do not establish a concrete gameplay PlayerObject parent. Parentage therefore remains unknown rather than null. The indirect update dispatch from scheduled PlayLayer to PlayerObject slot `+0x10` with `r1=r6` is established, but effective scaling/timebase and composed transforms remain unresolved. The native-to-serialized/desktop coordinate-rate mapping and completion behavior remain unproven and unmodeled.

### Runtime/scene artifact recheck (2026-12-05)

A fresh workspace and bundled-artifact inventory contained no live runtime scene observation or graph dump identifying the gameplay PlayerObject's parent. The static binary evidence is unchanged: parentage remains unknown, not null. The known conditional update dispatch does not establish effective `r1=r6` scaling/timebase or composed transforms; no correspondence to serialized object X or desktop `worldDistance` is proven. Completion remains unmodeled, and EndPortal ID, Type 0 gate/activation behavior, and jump/collision physics remain unresolved.

### Bounded method and constant sweep (2026-12-05)

The exact 15 requested PlayLayer/PlayerObject/GameObject methods were disassembled in one bounded pass. Per-method `FOUND` status, relevant direct calls/vtable slots, and offsets are recorded in the method table and xref summary in `analysis/mechanics_notes.md`. Central results: PlayLayer `+0x22c` supplies the player receiver for the conditional `+0x10` update vcall (`r1=r6`) and position-X reads; `+0x1dc` tracks maximum parsed GameObject X for EndPortal placement; spawn-check slot `+0x25c` is `GameObject::getSpawnXPos()` (field `+0x300`); PlayerObject integrates horizontal `+0x340` and vertical `+0x370` doubles. `+0x270` is the base trigger gate, distinct from activation marker `+0x319`. Placement literals `340/300/225` are observed in setup; `40` is the derived difference `340-300`. Serialized maxima are stream data, not identified `libgame.so` constants.

The sweep found no gameplay `addChild(PlayerObject)`/parent setter, no PlayerObject scheduler registration, and no direct coordinate/rate mapping from the native position to serialized X or desktop `worldDistance`. Parentage remains `UNRESOLVED_STATIC`, not null; effective `r1=r6` scaling/transforms remain unresolved. EndPortal serialized ID, Type 0 IDs 29/30/32/33 activation behavior and the gate/marker distinction, and jump/collision physics remain open. Completion remains unmodeled.

### Focused delta and trigger/jump/collision pass (2026-12-05)

A new direct register trace resolves the previously unexplained `r6` source without changing the parentage status. `PlayLayer::update` computes `r8=60*dt`, rounds `4*r8` via `roundf`, uses at least four loop iterations (raising the count to the rounded value when >4), and computes per-step `r6=r8/N`. Under loop gates, PlayerObject vtable `+0x10` receives this `r6` in `r1`, followed by `checkCollisions(r6)`. Normal PlayerObject update multiplies the argument by `0.9f`, passes that scaled value to `updateJump`, and uses it to integrate horizontal `+0x340` and vertical `+0x370` velocity doubles into its stored position. The sum across all N unskipped ordinary substeps is algebraically `54*dt` before velocity factors. `speedUp/down` add/subtract `0.0005` on the horizontal double from its approximate `5.7700019` initialization. These are native local-operation findings only; no desktop/world-coordinate equivalence follows.

Type 0 IDs 29/30/32/33 do not get the out-of-range customSetup writes to spawn flag `+0x2c4` and base trigger gate `+0x270`; the setup queue filters on spawn eligibility. The base trigger switch has conditional 29/30 tint and 32/33 ghost-effect cases, but their execution for positioned Type 0 records is not proven. `+0x319` is a separate activation marker used by `triggerActivated`/`getHasBeenActivated`/reset and by the touched RingObject path in `ringJump`; it is not the `+0x270` gate. `collidedWithObject` showed no Type 0 ID dispatch or use of those bytes in the inspected body. EndPortal remains explicit class creation/queue dispatch; its serialized ID is not resolved.

For jump/collision, only branch-local facts are promoted: `updateJump` checks fly/roll/gravity/input-state bytes and updates velocity-like `+0x370`; fly mode with gravity-clear clamps that value to `[-6.4,8.0]` via strict out-of-range tests. Collision code uses the four inclusive T1/T2-vs-object-rect-boundary comparisons, strict `+0x370` sign routes to snap-jump/hit-ground, and a scaled player rect (`0.3f,0.3f`) whose intersection branch destroys the player; false continues other checks. T1/T2 meanings and the complete jump/landing/death rules remain open. Gameplay parentage remains `UNRESOLVED_STATIC`; native position is not mapped to serialized X or desktop `worldDistance`, so completion stays unmodeled.

### Speed caller and jump/collision branch follow-up (2026-12-05)

`PlayerObject::speedUp()` and `speedDown()` each have one direct code caller in the scanned `.text`: `UILayer::pCommand(CCNode*)`. It obtains the gameplay player through `GameManager::getPlayLayer()` (`+0x138`) then `PlayLayer::getPlayer()` (`+0x160`), reads the command node tag through `CCNode::getTag()` (`+0x94`), and switch tag 1 calls `speedUp` while tag 2 calls `speedDown`. The methods add/subtract `0.0005` from `+0x340` and call `logValues`. No level-object or mode-specific direct callers were found in this xref pass.

The direct branch context is now stated narrowly: in fly-mode/gravity-clear `updateJump`, strict `< -6.4` and `> 8.0` tests store those bounds to `+0x370` only when exceeded. In `collidedWithObject`, the four inclusive T1/T2-versus-object-rect max/min comparisons branch into remaining checks, scaled-rect intersection, or velocity-sign branches; T1/T2 meanings remain unknown. Strict `+0x370 < 0` / `> 0` routes reach snap-jump/hit-ground operations, and a `getObjectRect(0.3f,0.3f)` intersection reaches `PlayLayer::destroyPlayer()` while false continues other checks. `PlayLayer::update()` calls `checkCollisions(r6)` after each enabled PlayerObject substep. These do not define an exhaustive landing/death model.

No Type 0 IDs 29/30/32/33 or EndPortal ID checks, nor `+0x270` gate access, were found in the inspected jump/collision routines. `ringJump` activates the touched RingObject through the `+0x1e8` virtual and then `powerOffObject` `+0x1f0`; its activation marker `+0x319` is not the base `+0x270` trigger gate. The broader trigger queue still does not prove Type 0 activation. Player parentage remains `UNRESOLVED_STATIC`, and no native-to-serialized/desktop coordinate mapping is claimed; completion stays unmodeled.

### T1/T2 and pCommand reference follow-up (2026-12-05)

The collision routine's T1/T2 values are temporary local floating-point candidates recomputed in `PlayerObject::collidedWithObject`; they are not stored as persistent object fields. Direct producer dataflow includes PlayerObject position Y, `flipMod`, branch-selected `10.0f/6.0f`, raw `+0x3b8`, the height field of the returned PlayerObject CCRect read via local `[sp+0x13c]`, and arithmetic including `-0.5f`; selected double pairs are staged at stack offsets `+0x08/+0x10/+0x20/+0x28` and copied to active compare slots according to fly `+0x3e0` and gravity-flip `+0x3e2` gates. The meaning of `+0x3b8`, the height term's role in the candidates, and T1/T2 physical meanings remain unassigned. `updateJump` updates velocity/state but does not store T1/T2; `PlayerObject::update` invokes it before `PlayLayer::update` performs the per-substep collision call with the same `r6`.

A bounded search of direct calls, code/data pointer values, relocation-backed references, and `UILayer::init()` setup did not find a direct caller or callback/selector registration for `UILayer::pCommand`. Its own body routes tag 1/2 to speedUp/down, but runtime invocation is not proven. No Type 0/EndPortal ID or `+0x270/+0x319` use was found in the inspected `updateJump`, `collidedWithObject`, or `PlayLayer::update` bodies. Parentage remains `UNRESOLVED_STATIC`; EndPortal ID, Type 0 activation, and coordinate/rate mapping remain open. Completion remains unmodeled.

### Focused object-ID and trigger-field follow-up (2026-12-05)

The focused `PlayLayer::createObjectsFromSetup`, `GameObject::objectFromString`, `GameObject::customSetup`, and `GameObject::triggerObject` review produced no direct serialized EndPortal ID resolution and no proof of Type 0 activation for IDs 29/30/32/33. `objectFromString`'s instruction at `0x148918` uses a GameObject vtable dispatch slot at byte offset `+0x270`; it is not a load/store of the GameObject data member at `+0x270`. The actual base gate is directly written by `customSetup` and read by `triggerObject`; `+0x319` appears in activation-marker accessors/reset/trigger methods, not as an ID-based setup rule. Keep the base gate `+0x270` distinct from activation marker `+0x319` and preserve all ID/activation questions as unresolved.

The UI review covered the remaining `UILayer` touch handlers and setup (`ccTouchBegan/Ended/Cancelled`, `onCheck`, `onPause`, `onDeleteCheck`, `pCommand`, and `init`). Touch methods route to pause/check/button/player-input handlers; `pCommand` still dispatches tags 1/2 to speed adjustment methods, but `init` contains no proven registration/reference to `pCommand`. Runtime invocation remains unproven. None of these UI findings changes the open coordinate/rate or gameplay-parent status: parentage is `UNRESOLVED_STATIC`, and desktop `worldDistance` at 220 units/second, clamped at maximum serialized X, remains comparison context only.

### EABI arithmetic and callback/ID xref addendum (2026-12-05)

The candidate-point arithmetic in `PlayerObject::collidedWithObject` uses named ARM EABI helpers: `[sp+0x13c]` is the returned PlayerObject CCRect's `+0x54` height field; it is multiplied by `0.5f` (`__aeabi_fmul`), converted to double (`__aeabi_f2d`), added to the branch-selected double in `[sp]`/`[sp+4]` (`__aeabi_dadd`), then converted back to float (`__aeabi_d2f`). That float and current PlayerObject X form a stack `CCPoint` passed to the position setter. The branch-selected double's role and the height term's role in T1/T2 remain unproven; no coordinate mapping follows from this arithmetic. `+0x3b8` remains two reads in this collision function and has no proven semantic label.

The focused full-function symbol branch scan found no direct call to `UILayer::pCommand`, and the ELF relocation table contains no relocation to that symbol. The raw Thumb address occurrence is its dynamic-symbol-table entry. The generic EABI helpers have many unrelated callers; their shared use does not identify an additional gameplay helper. The binary string table contains EndPortal class/method symbols but no direct serialized-ID clue. `PlayLayer::createObjectsFromSetup`/`GameObject` inspection and trigger dispatch still do not prove Type 0 activation for 29/30/32/33 or resolve the EndPortal ID. Preserve parentage as `UNRESOLVED_STATIC`, and keep native/serialized/desktop coordinate-rate equivalence open.

### Caller-frame and trigger-dispatch audit (2026-12-05)

`PlayLayer::checkCollisions` saves incoming float `r1` at its own `[sp+0x30]` and reloads it into `r1` at the direct `PlayerObject::collidedWithObject` call (`0x13824c`); the current object pointer is passed in `r2`. `collidedWithObject` then creates its own stack frame. In that frame, `[sp+0x13c]` is read through `r5+0x54` at the candidate-building sites; no direct store to that slot occurs in the function. `r5=sp+0xe8` is first supplied as the result-buffer argument for vtable slot `+0x1c8` (`GameObject::getObjectRect()`), whose callee chain is resolved in the following addendum as the returned PlayerObject CCRect height. The `[sp]`/`[sp+4]` double scratch is written on alternate branches from (a) `flipMod` plus a PC-relative floating literal through float/double helpers, (b) the object rectangle max-Y helper result, or (c) its min-Y helper result. The candidate-point path adds `0.5f` times the returned rectangle's height to whichever branch-selected double is active, converts to float, and constructs a point using PlayerObject X. The scalar's field provenance is resolved; its role in the candidates and all physical coordinate meanings remain unproven.

The bounded setup/trigger path also contains a `GameObject::getObjectKey() const` result comparison with `31` in `PlayLayer::createObjectsFromSetup`; it is not direct evidence for `getM_ID()` or for EndPortal/Type 0 IDs 29/30/32/33. `GameObject::triggerObject` retains its existing ID-indexed switch, while setup's spawn-eligibility gate and the distinct `+0x270` gate / `+0x319` marker do not prove Type 0 activation. `PlayLayer::checkCollisions` has no direct matching EndPortal/Type 0 ID test or access to those two GameObject data fields in this bounded disassembly. EndPortal serialized ID and Type 0 activation remain unresolved; no mapping to serialized X or desktop `worldDistance` is established.

### Returned CCRect height provenance (2026-12-05)

`GameObject::getObjectRect()` dispatches to its `(float,float)` overload with the return buffer, `this+0x2b0`, and `this+0x2b4`. The overload builds a local `CCSize` from `this+0x274/+0x278`, scales both components by those arguments, and conditionally swaps them when byte `this+0x2ac` is nonzero. It then constructs the returned `CCRect`. `CCRect::setRect` writes the fourth constructor component at rectangle offset `+0x54`; `CCRectGetMaxY` adds this value to base-Y at `+0x34`. This directly identifies the collision routine's `[r5+0x54]` (`[sp+0x13c]`) as the returned PlayerObject CCRect height/vertical extent. Its role in T1/T2 remains unknown; no collision or coordinate-rate semantics are inferred from the field name.

### Bounded object-ID and trigger reachability check (2026-12-05)

The serialized key-1 integer is converted for `keyToFrame` and stored as `GameObject::objectKey` through `setObjectKey`; `customSetup` and base `GameObject::triggerObject` use that same field (`+0x314`). `PlayLayer::createObjectsFromSetup` compares `getObjectKey()` with `31` (`0x139420`), but that is not an EndPortal identity check and does not settle IDs 29/30/32/33. `checkSpawnObjects` contains no ID/type switch: only pending-list membership, the strict spawn-X/player-X test, and a virtual trigger call determine dispatch. Parsed objects reach the source queue only when `getShouldSpawn` is true.

The generated EndPortal is created separately via no-argument `EndPortalObject::create`; its `init` clears base gate `+0x270`, while its `triggerObject` override proceeds through its own completion action path rather than the base object-key switch. No serialized ID is assigned to or matched with it in the inspected setup/portal routines. The base trigger switch is gated by `+0x270` and has conditional cases 29/30 (tint) and 32/33 (ghost effect), but those bodies do not show Type 0 runtime reachability. `customSetup` does not set the spawn flag `+0x2c4` or trigger gate for these in-range Type 0 IDs, so the standard queue path excludes them. `RingObject::triggerActivated` sets `+0x319`, a separate marker; it does not set the base gate. EndPortal serialized ID and Type 0 activation remain unresolved.

### Ten-stream ID / end-of-level data audit (2026-12-05)

Counted positioned records by key-1 ID in every extracted stream and checked records at each serialized maximum X. The IDs `29/30/32/33` occur respectively: Stereo Madness 6/6/0/0; Back On Track 5/5/0/0; Polargeist 8/8/1/1; Dry Out 23/15/0/0; Base After Base 6/6/1/1; Cant Let Go 5/3/0/0; Jumper 25/9/0/1; Time Machine 12/12/1/1; Cycles 3/3/0/0; xStep 5/4/0/0 (totals 98/71/3/4). No key-1 ID 34 record is present in these ten streams. The IDs at maximum X are 16, 8, 6/7/8/9, 3/8, 1/8/41, 3, 17, 2/3/9/17, 1, and 4/6/7 in level order; none is 29/30/32/33/34. These data patterns do not map the generated EndPortal to a serialized ID.

The existing binary evidence remains conditional: `customSetup` excludes standard Type 0 IDs from its recovered spawn queue; base `triggerObject` contains gated switch cases for 29/30/32/33; EndPortal is separately generated and its override follows a completion-action sequence. The editor frame mapping (`29/30/32/33` to tint/ghost frames, `34` to `edit_eLevelEnd`) is not an activation or EndPortal-ID proof. Both EndPortal serialized ID and Type 0 activation remain `UNRESOLVED_STATIC` for this pass.

### Host-testable parser and desktop-shell cross-check (2026-12-05)

The ten extracted files contain 18,745 records: 18,736 positioned records spanning 37 distinct key-1 IDs, plus nine `kS1` settings records. Each of the 37 observed IDs has a mapped frame in the explicit core switch. The nine settings headers (levels 1–9) include `kS1`–`kS6` and `kA1`; level 10 has no settings header. Tests directly check all ten catalog slots, the settings color/audio interpretation, representative full placement transforms, and every observed stream ID's frame-map presence. Existing parser behavior also preserves unrecognized fields and rejects malformed pairs, duplicate keys, partial position pairs, non-finite coordinates/durations, and invalid typed values.

This is a host parser/catalog audit, not an assertion that every mapped frame exists in installed assets or that sprite bounds match native hitboxes. Core placement carries flip X/Y, rotation, tint RGB, and tint duration; the current Cocos adapter applies flips, rotation, and tint color but does not animate the duration. Neither the parser nor the client establishes equivalence between serialized X and `worldDistance` (which advances at the provisional 220 units/second and clamps to maximum serialized X).

Shell wiring observed in source: number keys 1–9 select matching built-ins and 0 selects 10; Space/Up key edges and touch begin/end call jump input; R retries; Escape toggles pause. AppDelegate configures 960x540 show-all at 60 Hz, loads discovered search paths, and maps Win32 minimize/restore to stop/start animation. Desktop mobile service methods are local no-ops or fail-closed defaults. Audio selection prefers an available selected track, falls back to `menuLoop.mp3`, then silence. No completion signal is wired in the scene. The global Win32 window-procedure scene pointer is now cleared by the scene destructor, avoiding a stale callback target during teardown.

Build orchestration is offline/local by design: the GLEW preparer and Windows dependency builder verify pinned SHA-256 archives, reject unsafe archive paths/special entries, disable GLEW registry cloning in offline generation, constrain Windows dependencies to x64/static builds, and preserve notices plus provenance manifests. The CMake dependency module requires exact local package configs/targets and refuses WebP unless separately audited. `build_win64_deps.py` now records MSVC's compiler banner when `cl --version` emits it while returning nonzero. Provenance and retained notices are not legal approval; human license/notice review remains pending. Windows and optional Cocos builds are not established by the host-only checks.
