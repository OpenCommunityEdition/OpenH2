# M0 networking, matchmaking and social baseline

**TU 1.5 Debug defines client behaviour.** Keep downloaded rules separate
from client defaults. The team has access to the Blam-Network fork.
No historical playlist files, live session or original Xbox were used here.

## Native service lifetime

Keep the original game system slots and frame order. Native Debug and Release
leave developer services inactive, including during shutdown and restart.
Player networking, local diagnostics and authored gameplay scripts retain
their own paths. The [x86 service check](../port/tests/test_tu_network.py)
runs the TU callbacks twice without linking a transport or script interpreter.

Native sessions keep local diagnostic information. Developer file uploads
follow the existing unavailable-service path, including the completion callback.
Scripted test results stay out of player statistics. Real match results still
use the game results path. Verify startup and restart again in the linked game.

## TU Debug join checks

The [squad status writer](../versions/02.09.27.09809_TU1.5/source/networking/logic/network_session_interface.cpp#L1415-L1419)
advertises protocol 2, Xbox platform 0, Debug type 2 and build and minimum
9809. With the default checks enabled, [build compatibility](../versions/02.09.27.09809_TU1.5/source/networking/network_utilities.cpp#L323-L364)
requires the same executable type and a remote version range that includes
9809. The [2004 builds](m0-retail.md#build-and-admission-results) have
different types even when the number agrees.

The [remote join checks](../versions/02.09.27.09809_TU1.5/source/networking/logic/life_cycle/life_cycle_handler_joining.cpp#L164-L264)
run before accepting a squad. Passing leaves the join **in progress**.

| Input | Result in the TU executable |
| --- | --- |
| Five types and six valid version ranges per type | Only type 2 with build/minimum 9809/9808, 9809/9809, 9810/9808 or 9810/9809 passes. |
| Compatible build, wrong session class | Reject. The client expects System Link when disconnected and Xbox Live when connected. |
| Open squad | Count public slots, even with an invitation. Two local players fit two public slots. One public and two private slots fail. |
| Invitation only | Require an invitation and enough private slots. A closed squad rejects even an invited player. |
| Squad joining, matchmaking, starting a match or in a match | The final state check can replace an earlier failure. For example, a joining squad returns “target is joining” even for type 4. |

From the repository root with the [x86 CI toolchain](../.github/workflows/port.yml)
run `python -m unittest discover -s port/tests -p test_tu_network.py -v`.
The [desktop probe](../port/tests/test_tu_network.py) compiles the original
status assignments and decision functions. It checks the squad field offsets
and supplies only the two handler fields used by the caller.

Locally run `python port/tests/check_tu_network.py` with the [pinned TU
executable, map and Unicorn](m0-retail.md#repeat-the-tu-checks). The
[replay](../port/tests/check_tu_network.py) runs the status writer from
`+0x15F` to before `+0x17B`, then the build function and remote checks.
Both tests use 30 builds and 19 synthetic join cases. They supply the
connection state and suppress diagnostic output. Verify packet handling,
actual joins and play in both directions separately on System Link and
Blam-Network.

## TU Debug ranking and playlists

**Skill index 20 starts at 3,000 XP.** Under the TU built-in rules a
player at 20 drops to 19 at 2,875 XP and stays at 20 at 2,876. The
[September check](#client-cases) used 7,750 and 7,751. Use the TU values
for the port. The first promotion threshold that differs is index 3
(300 XP in TU, 400 in September). These indices are zero-based.

| Original TU path | Verified with the pinned executable and desktop probe |
| --- | --- |
| [Leaderboard defaults](../versions/02.09.27.09809_TU1.5/source/networking/network_configuration.cpp#L310-L473) | Checked the 2,316-byte record, thresholds 0–49 and the XP just below each promotion. At each of 49 demotion midpoints checked the midpoint and both neighbours. Index 49 starts at 10,250 XP. |
| [Pairwise scoring](../versions/02.09.27.09809_TU1.5/source/networking/logic/network_leaderboard.cpp#L1498-L1540) | All 7,500 win, tie and loss deltas for skills 0–49 matched the independent calculations. Against another player at index 20 the deltas are +100, 0 and −75 XP before any match aggregation. |
| [Hopper construction](../versions/02.09.27.09809_TU1.5/source/game/multiplayer_game_hopper_file.cpp#L819-L966) | Slots 0–6 were valid. Slots 7–15 were empty. Compared all 16 records including skill limits and start delays without UI tags. |
| [Playlist selection](../versions/02.09.27.09809_TU1.5/source/game/multiplayer_game_hopper.cpp#L514-L581) | The seven lists held 14, 24, 6, 12, 24, 12 and 24 entries in order. Compared all 116 map IDs, preferences and built-in variant choices. |
| [Party skill](../versions/02.09.27.09809_TU1.5/source/networking/session/network_session.cpp#L1003-L1045) | Two squads across the seven active configurations, 28 results. With skills 0, 20 and `NONE` together and 49 in the other squad, the first player stays at 0 in slot 0 and reaches 14 in slots 1–6. Other skills stay unchanged. This tests adjustment only. |
| [Player](../versions/02.09.27.09809_TU1.5/source/networking/logic/network_leaderboard.cpp#L1542-L1641) and [clan](../versions/02.09.27.09809_TU1.5/source/networking/logic/network_leaderboard.cpp#L1435-L1496) XP | 18 final standings cover all three guest slots, observers, teammates, other hoppers, unranked players, team scores, ties, last-slot opponents and XP limits. A loss of 75 and one of 52 average to a loss of 63. |
| [Weighted picks](../versions/02.09.27.09809_TU1.5/source/game/multiplayer_game_hopper.cpp#L334-L414) | The TU picker matched 941 decisions and final seeds. With the same inputs, the x86 probe reached all 116 entries. |
| [Candidate order](../versions/02.09.27.09809_TU1.5/source/networking/logic/logic_matchmaking_seeker.cpp#L1024-L1068) | Compared all 36 ordered pairs. Higher desirability wins. Only the first candidate's completed default QoS test enables the lower ping comparison. Then prefer a smaller skill gap and fewer players needed. Reversing mixed completion flags can change which fields decide. |

Run `python -m unittest discover -s port/tests -p test_tu_matchmaking.py -v`
with the desktop compiler. The [probe](../port/tests/test_tu_matchmaking.py)
compiles the TU initializers, decision functions and playlist table selection
in isolation. Each player record has a 12-byte identifier at byte offset 2.
The native [guest check](../versions/02.09.27.09809_TU1.5/source/game/players.cpp#L5784)
copies it into an aligned XUID before applying the TU guest mask.
The separate [variant test](#tu-built-in-variants) builds the complete entries.

Run `python port/tests/check_tu_matchmaking.py` locally with the [same TU
files and Unicorn](m0-retail.md#repeat-the-tu-checks). The [executable replay](../port/tests/check_tu_matchmaking.py)
constructs the configuration storage interface and uses the default data
callback. It observes variant requests in the original playlist builder.
Both tests verify SHA-256 digests of the leaderboard, all hopper records
and the ordered little-endian tuples of slot, map ID, preference and variant
ID (four 32-bit integers). The digests identify test results only.

The [original random range](../versions/02.09.27.09809_TU1.5/source/math/random_math.h#L87-L91)
uses the upper 16 bits after advancing the local seed. For each of the seven
playlists, 130 initial seeds exercise every entry. Four more cases cover
a forced index, an out-of-range index, requesting index zero with map 10
missing and no installed maps. A valid override keeps the seed. An unavailable
override falls back to a weighted choice. With no maps, the call fails and
preserves the seed and both outputs.

For three more draws, the tests give the first three entries of slot 0
weights of 0, 500 and 2,000 and make the middle map unavailable. The
effective weights are 1, 0 and 1,000. Seeds 1,972, 1,974 and 1,969 draw
tickets 1, 2 and 1,001, selecting indices 0, 2 and 2.

The local replay checks a digest of all 116 adjusted 304-byte variants
in order with no UI tags. Each successful pick must return the selected
map and all 304 bytes. The desktop test uses distinct generated records
to check the copy. Both supply playlist reads and map availability.

### TU built-in variants

Run `python port/build.py game --report-only` on desktop x86 and
`python port/tests/check_tu_matchmaking.py` locally with the pinned executable.
The [native test](../port/tests/tu_variants.cpp) calls the original
[playlist builder](../versions/02.09.27.09809_TU1.5/source/game/multiplayer_game_hopper.cpp#L496-L591)
for each of the seven active slots. It uses the TU
[mode defaults](../versions/02.09.27.09809_TU1.5/source/game/game_engine_util.cpp#L455-L679),
[built-in variants](../versions/02.09.27.09809_TU1.5/source/saved_games/game_variant.cpp#L294-L509)
and native 16-bit string operations. Both runs start without scenario text.
The harness isolates these functions while the complete game units still
fail to compile.

The [comparison](../port/tests/check_tu_variants.py) checks the count in
each slot and one SHA-256 over all 116 ordered entries, 892 bytes each.
This covers the map ID, preference, names and all 304 bytes of the adjusted
variant. TU disables tie resolution, observers and joining in progress.
All nine map-name fields stay empty because the lookup precedes the map ID
assignment. Preserve that order.

Verify downloaded overrides, installed content and persistent awards separately.
These client defaults cannot establish which rules a historical server deployed.

## Run the checks

The remaining 2004 checks preserve September code verification only.

Use the [x86 CI toolchain](../.github/workflows/port.yml) from the repository root.

```sh
python -m unittest discover -s port/tests -p test_network_services.py -v
python port/tests/check_sep27_replay.py
```

For a local comparison, use the audited disc and Unicorn 2.1.4 as in the
[retail setup](m0-retail.md). Keep the ISO outside CI.

```sh
python port/tests/check_retail_matchmaking.py --image "path/to/Halo 2.iso"
```

1. [The x86 probe](../port/tests/sep27_matchmaking.py) compiles selected
   sep27 definitions and branches with minimal surrounding state. It builds
   the seven hoppers, exercises the client cases below and returns the
   initialised records to [the tests](../port/tests/test_network_services.py).
2. [The retail check](../port/tests/check_retail_matchmaking.py) verifies
   the executable identity through [the existing loader](../port/tools/check_retail_build.py).
   It runs bounded x86 calls with synthetic inputs in memory. A different
   executable stops the check before emulation. The first differing byte
   identifies the record and offset. A synthetic change to hopper 2 tests
   this failure path.
3. [LocalNetwork](../port/tests/local_network.py) is an in-process test
   service. Each test starts with empty state and two synthetic users.
   It has no connection to Xbox Live, Blam-Network or a running game.

## Rules and provenance

Source revision `302d59586122138b0129ba7cd33df7169d223543`, build
`02.09.27.09809`. The two local version IDs are SHA-256 digests of the
following initialised x86 records in order. They identify the test inputs.
They are neither wire fields nor versions of deployed playlists.

| Input | Records | Version ID |
| --- | --- | --- |
| [Network defaults](../versions/02.09.27.09809/source/networking/network_configuration.cpp#L129-L399) | Two good-host thresholds, lifecycle matchmaking, seeker, leaderboard | `3ab3babfa14d534489c2792cc005229b23c03bac40b1898ed268ae662731f63e` |
| [Hopper defaults](../versions/02.09.27.09809/source/game/multiplayer_game_hopper_file.cpp#L620-L948) | Slots 0–6 in order, no UI tag globals | `f89e2ae24b771e2061d10cd0a2141f19b392b5eedc4a9672859fab7400c30013` |

The [retail function index](https://github.com/kirklandsig/halo2-decompiled/blob/75c48a9959e816cf8410e22a317778d2ecd3c321/config/functions.csv)
provided address leads. The local Windows x86 comparison used the disc's
own `default.xbe`. Configuration initialiser `0x66330` produced matching
8, 36, 424 and 2,316 byte blocks. Builder `0x193C70` produced seven matching
1,556 byte records, including all 16 start delays per hopper. We returned
null at the UI lookup at `0x193708` and omitted string lookup in the probe.
Localised text, variant lists, the rest of the network configuration and
downloaded overrides remain unverified. If `network_configuration.dat` or
`multiplayer_hopper.dat` surfaces, record its date and origin before running
a separate comparison.

| Slot | Built-in type | Board | Players | Squad | Maximum start delay / give up (seconds) |
| --- | --- | --- | --- | --- | --- |
| 0 | Ranked FFA | 1 | 4–8 | 1 | 30 / 150 |
| 1 | Ranked small team | 2 | 6–8 | 1–4 | 30 / 150 |
| 2 | Ranked head-to-head | 3 | 2 | 1 | 30 / 120 |
| 3 | Ranked big team | 4 | 10–16 | 1–5 | 45 / 300 |
| 4 | Small clan | 25 | 6–8 | 3–4 | 0 / 120 |
| 5 | Big clan | 26 | 12–16 | 6–8 | 0 / 120 |
| 6 | Unranked small team | 5 | 4–8 | 1–8 | 30 / 150 |

These are built-in limits. Full games start with zero delay, including
two players in slot 2. The base search timeout is 240 seconds with a
60-second random range. That timer is separate from a hopper's give-up time.

## Client cases

**Both builds.** The [independent scoring oracle](../port/tests/check_sep27_replay.py)
passed for the [sep27 routines](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1470-L1662)
and Shipping at `0x746B0` and `0x74970`. All 7,500 pairwise XP deltas
(win, tie and loss for skills 0–49), 50 level entries and 49 demotion
midpoints at −1, 0 and +1 XP agreed. Skill 20 falls to 19 at 7,750 XP
and stays 20 at 7,751.

All 36 ordered comparisons of six candidates agreed between the
[client comparator](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L965-L1010)
and Shipping at `0x90F10`. Higher desirability wins. On a tie the first
operand's default QoS completion flag alone enables the lower ping
comparison. Then prefer the smaller skill gap and fewer spaces needed.
Mixed completion flags can make the comparison asymmetric. This says
nothing about which candidates the service returns.

**Sep27 only.** The remaining checks exercise isolated client decisions.
Verify these cases with TU Debug and the native client before signing off parity.

| Decision | Fixed input and observed result |
| --- | --- |
| [Scoring](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1593-L1629) | Four eligible players at skill 20 and 8,000 XP, distinct finishes. Signed averaging gives +100, +33, −33, −100. The harness supplies eligible opponents. |
| [Party adjustment](../versions/02.09.27.09809/source/networking/session/network_session.cpp#L983-L1024) | Skills 0 and 20 together, 49 in another squad. The lower skill becomes 14 in slot 1, stays 0 in slot 0 and stays unknown for NONE. Slot 0's solo limit still applies. |
| [Bounds](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L464-L490) | Skills 19–20, permitted 14–26. Tolerance 0, 3, 6 gives 19–20, 16–23, 14–26 with minimum scores 200, 150, 100. NONE removes both bounds. |
| [Expansion](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L718-L751) | At maximum tolerance a short ranked response stops. Unranked drops the bounds. A full page of 50 retries at 149 total and stops at 150. |
| [Desirability](../versions/02.09.27.09809/source/networking/logic/logic_matchmaking_seeker.cpp#L776-L851) | English squad of two at skill 20 with 262,144 bps both ways. Exact fit and equal skill give 150. A German session with a weaker host, 181 seconds waiting and 150 ms ping gives 150 + 360 + 100 − 50 + 65 = 625. Gaps 4 and 5 alone give 40 and 0. |
| [Team swap](../versions/02.09.27.09809/source/networking/network_team_picker.cpp#L798-L832) | Given eligible swaps, reduce player imbalance first. At equal counts, skill and pairwise imbalances (2, 0) → (1, 2) improve 14 → 13 under 7:3 weighting. A 21 → 21 tie keeps the incumbent. |
| [Map and variant](../versions/02.09.27.09809/source/game/multiplayer_game_hopper.cpp#L346-L387) | Weights 0, 500, 2,000 with the middle map missing become 1, 0, 1,000. Supplied draws 1, 2 and 1,001 select entries 0, 2 and 2. All missing leaves NONE. |

## Service assumptions

These are fixture choices. No service contract has been agreed.

- `begin` binds a task to a signed-in controller's account. `complete`
  delivers it once. At the scripted deadline `advance` returns expired IDs.
  Cancellation, sign-out and teardown invalidate pending work. Reconnect
  and deliver an old reply to verify that it cannot change the new party.
  The fixture uses one party and disbands it when a member signs out.
- The leader invites an unrestricted local account. Only that account
  sees the notification and can accept. Switching accounts clears it.
  The restriction flag stands in for a service decision.
- [Query parameters](../versions/02.09.27.09809/source/networking/online/title_specific_matchmaking.cpp#L58-L132)
  include hopper, average skill, optional limits and squad buckets through
  8+. The fixture takes squad size directly, checks each hopper's limits,
  filters by hopper, space and inclusive bounds, then orders by distance
  from the mean with stable ties. With 52 eligible sessions the closest
  arrives last and still makes the first 50. Historical filtering, ordering
  and pagination remain open.
- A ranked report carries both version IDs. Reject stale versions, ignore
  unranked results and keep one observation per game instance and reporter.
  A changed retry returns a conflict. The fixture never settles disputes
  or writes ranks. Roster validation, arbitration, persistence and actual
  service outcomes remain open.

## Feature inventory and acceptance tests

The links identify sep27 entry points. Operations and recovery checks below
are proposed for the [Phase 1 service checklist](phase-1.md#halo-2-services-in-blam-network).
All rows need in-game verification. The fixture covers only the cases above.

| Feature and caller | Owner and operation | In-game check, failure and recovery |
| --- | --- | --- |
| [Offline and split-screen](../versions/02.09.27.09809/source/networking/logic/network_life_cycle.cpp#L118-L133) | Local squad and controller profiles. No service request. | Start campaign, co-op and custom games with service unavailable. Leave and restart without residual online state. |
| [System Link browser](../versions/02.09.27.09809/source/interface/screens/screen_network_squad_browser.cpp) and [broadcast search](../versions/02.09.27.09809/source/networking/logic/network_broadcast_search.cpp) | LAN peers discover and join through the local session. No Blam-Network dependency. | Discover, filter incompatible builds, join, play, lose the host and rediscover on separate machines. Check LAN voice independently. |
| [Online tasks](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp#L132-L152) and [progress UI](../versions/02.09.27.09809/source/interface/screens/generic_online_task_process.cpp#L143-L185) | Controller or session owns the task handle. Process logon first, then active tasks, then the clan cache. [Dispose](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp#L262-L327) on exit. | Check success, inactive, invalid and failed tasks, cancel during progress and retry. Record each timeout and visible error. Reject stale completions. |
| [Account and guest](../versions/02.09.27.09809/source/networking/online/online_account_xbox.cpp#L280) | Controller → account or sponsored guest. Sign in, refresh privileges, switch or sign out. | Check all four slots, restricted users, guest numbers, sponsor loss and expired sessions. Reauthenticate without inheriting a previous controller's messages. |
| [Friends, clanmates and recent players](../versions/02.09.27.09809/source/interface/screens/screen_online_y_menu.cpp#L418-L450) | Per-user [buddy list](../versions/02.09.27.09809/source/networking/online/online_friends_list_xbox.cpp#L237) and encounter history. Find, request, answer, remove and enumerate. | Accept and decline on different accounts, find a recent opponent, disconnect during refresh and compare both views after reconnect. |
| [Presence](../versions/02.09.27.09809/source/networking/online/online_presence_xbox.cpp#L103) and [notifications](../versions/02.09.27.09809/source/interface/screens/screen_online_notification_beeper.cpp) | Account publishes permitted presence, subscribes to changes and clears subscriptions. | Appear offline, change title or privacy, deny joins, suppress duplicate notifications and clear on logout. |
| [Invites and joins](../versions/02.09.27.09809/source/networking/logic/network_life_cycle.cpp#L135-L152) | Inviter and recipient exchange, revoke or decline an invitation. Joining handler takes local players and invitation status. | Accept a stored invite, try an expired one, cancel a failed join and regroup. Verify arbitration forfeit on transition. |
| [Pregame lobby](../versions/02.09.27.09809/source/interface/screens/screen_multiplayer_pregame_lobby.cpp) and [joinability](../versions/02.09.27.09809/source/networking/logic/network_session_interface.cpp#L207-L226) | Leader controls party privacy. The directory advertises membership and available slots. | Verify open, established, non-full squads. Suppress ordinary joinability in campaign and match states. Check guest limits, delegation and regrouping. |
| [Session and authority](../versions/02.09.27.09809/source/networking/session/network_session.cpp) | Session host owns membership and round changes. Service creates, updates, resolves and deletes [listings](../versions/02.09.27.09809/source/networking/online/online_session_xbox.cpp#L239). | Validate peer identity, membership, sender authority and sizes. Test simultaneous joins, host migration, stale listings, reconnect and final cleanup. |
| [Quickmatch and Optimatch](../versions/02.09.27.09809/source/interface/screens/screen_xbox_live_main_menu.cpp#L209-L249) | [Lifecycle handler](../versions/02.09.27.09809/source/networking/logic/life_cycle/life_cycle_handler_matchmaking.cpp#L95) gathers and [searches](../versions/02.09.27.09809/source/networking/online/online_session_xbox.cpp#L71). Client measures QoS, chooses sessions and teams. | Play all seven slots, alternate ranked and unranked, test blocked joins, unavailable maps, timeouts, cancellation and return to lobby. |
| [Clans](../versions/02.09.27.09809/source/networking/online/online_clan_xbox.cpp#L138) and [privileges](../versions/02.09.27.09809/source/interface/screens/screen_clan_member_privileges.cpp) | Clan and member identities own roster and role operations. | Create, recruit, decline, accept, change privileges, remove, leave and disband. Deny unauthorised changes. Refresh cached roster and check both clan boards. |
| [Messages](../versions/02.09.27.09809/source/interface/screens/screen_xbox_live_message_send.cpp) and [inbox](../versions/02.09.27.09809/source/networking/online/online_messaging_xbox.cpp#L232) | Sender and recipient own summaries, text checks, [voice attachments](../versions/02.09.27.09809/source/interface/screens/screen_voice_message_record.cpp), read state and deletion. | Record, send, play and delete with separate users. Reject disallowed text, interrupt a transfer and retry without duplicates. |
| [Feedback](../versions/02.09.27.09809/source/interface/screens/screen_live_feedback_dialog.cpp#L143-L158) | Controller submits the selected player or message target to [online_user_feedback](../versions/02.09.27.09809/source/networking/online/online_friends_list_xbox.cpp#L742) and moderation. | Confirm or cancel negative feedback. Test invalid target, outage, retry and moderation receipt. |
| [Live voice](../versions/02.09.27.09809/source/networking/online/voice_observer.cpp#L110), [routing](../versions/02.09.27.09809/source/networking/online/voice_routing.cpp#L41) and [mute lists](../versions/02.09.27.09809/source/networking/online/online_mute_list_xbox.cpp#L55) | Account owns mute state. Local players and peers own capture, masks, talker registration, routes and playback. | Log who hears whom in lobby, team and proximity cases. Switch headset, TV and voice mask, mute per user, reconnect and clear departed talkers. |
| [Arbitration](../versions/02.09.27.09809/source/networking/logic/network_leaderboard.cpp#L1006-L1228) and [statistics](../versions/02.09.27.09809/source/networking/online/online_statistics_xbox.cpp#L68) | Register instance, roster, board and rule versions. Service reconciles reports and recomputes standings. | Test ties, quitters, migration, conflicting retries, current and peak skill, wins, XP, completions, weekly and monthly boards after login. Isolate player, clan, custom and unranked results. |
| [Storage](../versions/02.09.27.09809/source/networking/online/online_storage_xbox.cpp), [MOTD](../versions/02.09.27.09809/source/networking/online/online_message_of_the_day.cpp#L199) and [playlist refresh](../versions/02.09.27.09809/source/game/multiplayer_game_hopper_file.cpp#L950) | Title service supplies dated configuration and announcements. Client owns cached and built-in state. | Check missing, stale and interrupted updates, eligibility restrictions, fallback and subsequent successful refresh. Preserve the round's initial versions. |
| [Content](../versions/02.09.27.09809/source/networking/online/online_content_download_xbox.cpp#L74) and [title update](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp#L155) | Title and account check availability, authorisation and versions. | Test missing content, insufficient space, interrupted installation and restart. Keep retail files local. |

## Halo 2 integration requirements

Target a versioned Halo 2 service compatible with [Blam-Network/api](https://github.com/Blam-Network/api).
The team has write access to [OpenCommunityEdition/BlamNetwork-api](https://github.com/OpenCommunityEdition/BlamNetwork-api).
Its [initial main revision](https://github.com/OpenCommunityEdition/BlamNetwork-api/tree/c2ac57c5e4ad4be785f5897f69fca0447bc89bcd/src)
has Halo 3 and Reach modules under `lsp`, with no Halo 2 module or `ares_live`
source directory. Keep the service address and API version configurable
in the client adapter. Local profiles and System Link must work offline.
Use the [OpenH3 reference at `760aaf85`](https://github.com/Blam-Network/api/tree/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live)
for design review. Its [module](https://github.com/Blam-Network/api/blob/f02f28dd5a44b692cf20581ef16db564976f564d/src/ares_live/ares_live.module.ts)
was present on `feature/ares-live-signalling` at `f02f28dd`. The same path
was absent from [main at `c2ac57c5`](https://github.com/Blam-Network/api/tree/c2ac57c5e4ad4be785f5897f69fca0447bc89bcd/src).
Before live integration, confirm the deployed revision,
service owner, staging endpoint and test accounts. Record which local
assumptions differ from the deployed service and repeat affected checks.

Evaluate the existing [session lifecycle](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/sessions/session.controller.ts),
[peer signalling](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/websockets/websockets-server.ts),
[cleanup](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/sessions/session-cleanup.service.ts)
and [stats processing](https://github.com/Blam-Network/api/blob/760aaf85e5c59b3ce431bbf8af77cf269ccb8f3e/src/ares_live/statistics/stats.service.ts).
Trace Halo 2 formats and rules through the TU Debug client. Label
unverified server behaviour explicitly.
Keep each title's sessions, permissions, leaderboards and storage isolated.
Test existing Blam-Network clients after changes to shared services.

**Client.** Keep the original menus and [online tasks](../versions/02.09.27.09809/source/networking/online/online_task_xbox.cpp).
Translate each operation in `port/src/online/`. Record its caller, owning
user or session, API operation, response, timeout, cancellation and error
shown to the player. Complete tasks in the game's update order. Discard late
responses after sign-out, profile changes or session teardown.

**Service.** Blam-Network owns online identity, social state, access checks,
session discovery and persistent results. Map each signed-in user and permitted
guest to the correct local controller and game identifier. Reuse common
account services where available. Test through the game UI against a
deployed API with separate accounts and machines.

Use one contract for local fixtures and staging. Agree on ownership,
request and response fields, permission failures, retries and task
lifetimes before integrating. Exercise the [feature inventory](#feature-inventory-and-acceptance-tests)
through the original menus. Test find-by-name and permitted friend joins,
message deletion, moderation receipt and users who must not hear each
voice transmission. Separate authorised service content from the player's
required local game files. No service may supply a missing game installation.

### Ranking and match assembly

Carry the two rule versions from round registration through persistence.
Replay the [TU client cases](#tu-debug-ranking-and-playlists) against the port and
the authorised service with identical inputs. Preserve eligible opponents,
team placements, signed averaging, multipliers and XP limits. Score clan
matches by opposing clan. Keep player, clan, custom and unranked results
isolated. Compare search expansion, session ranking, team balancing and
weighted game selection independently.

Test the 50-result page limit with more than 50 eligible sessions. Track client
selection separately from historical Xbox Live filtering and ordering.
For each service decision record the reference and what remains unknown.
Leave disputed outcomes open until verified. Require the service to
validate roster and reports, recalculate awards independently and apply
each result once across retries and migration. Check first and later
writes, current and peak skill, XP, wins, completions, weekly and monthly
boards and displayed rank after signing back in.

### Transport

Keep GuvenHuso's reported two-instance System Link case as a local
regression test. Verify separate-machine discovery and gameplay independently.
Preserve the game's simulation and host authority. Use
Blam-Network for online session membership, signalling and voice permissions.
Test gameplay and voice traffic separately across real networks, including
restricted NAT, relay fallback where needed, packet loss and host migration.
Verify that players who leave lose access. Keep System Link independent
of Blam-Network. A successful API response alone cannot prove gameplay,
voice delivery or Xbox peer compatibility.

## What remains blocked

There is no authorised Blam-Network endpoint, test account set or historical
server trace. No game client, live peers, original hardware, headset routing
or mixed Windows/Linux match was exercised. Step 8's reported same-PC test
does not establish [transport compatibility](phase-1.md#multiplayer-and-blam-network).
Repeat [admission](m0-retail.md#remaining-r3-checks) through actual sessions.
The tests leave matching sources, packets, protocol and game behaviour unchanged.
