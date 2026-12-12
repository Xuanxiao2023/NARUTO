# Effect Action Reference

`CardDefinition.effects` is an ordered list. Each item is executed if its
`conditions` pass. `target` defaults to `"ENEMY"`; use `"SELF"` for the source
combatant. Enemy skills use `"PLAYER"` to target the human combatant, `"SELF"`
for the enemy. Unless stated otherwise, values are integers.

## Targeting and scaling

```json
{
  "action": "DEAL_DAMAGE",
  "value": 0,
  "per_unit": 10,
  "scale": "TARGET_STATUS",
  "scale_key": "HIRAISHIN_MARK",
  "hits": 1,
  "hits_scale": "NONE",
  "ignore_block": false,
  "guaranteed_hit": false,
  "true_damage": false,
  "consume_scale": false,
  "max_units": 0,
  "bypass_clones": false,
  "conditions": []
}
```

`scale` values:

| scale | unit count |
| :--- | :--- |
| `NONE` | 1 |
| `CLONES` | source shadow clones |
| `TARGET_STATUS` / `SELF_STATUS` | stacks of `scale_key` |
| `MISSING_HP` | source missing HP |
| `CURRENT_HP` | source current HP |
| `TARGET_CURRENT_HP` | target current HP |
| `TARGET_MISSING_HP` | target missing HP |
| `HAND_SIZE` | cards in hand |
| `SUMMON_COUNT` | active summons |
| `BLINDNESS` | source blindness stacks |

Damage is `value + per_unit * units`. `hits_scale: "CLONES"` makes the hit count
`hits + source.clones`; `hits_scale: "TARGET_STATUS"` uses the target's
`scale_key` stacks. `consume_scale` removes the scaled units first (or after
capturing units, for `CLONES`/status stacks).

`ignore_block` / `true_damage` skip block; `guaranteed_hit` skips accuracy and
dodge. A card tagged `HIRAISHIN` hitting a marked target receives guaranteed hit
and full block penetration automatically.

## Actions

| Action | Key fields | Behaviour |
| :--- | :--- | :--- |
| `DEAL_DAMAGE` | `value`, `hits`, scaling, flags | Runs the full damage pipeline: dodge, summon intercept, block, clone shield, HP, Izanagi/cheat death. |
| `DAMAGE_SELF` | `value` | Self-damage through the damage pipeline (bypasses block/clones, can trigger Izanagi). |
| `LOSE_HP` | `value` | Direct HP loss, then lethal handling. |
| `SET_HP` | `value` | Sets HP, clamped to `0..effective_max_hp`. |
| `HEAL` | `value`, optional `per_unit`/scale | Heals, capped at effective max HP. |
| `HEAL_PERCENT` | `value` | Heals `value%` of effective max HP. |
| `GAIN_BLOCK` | `value`, optional scale | Adds block. |
| `GAIN_BLOCK_PERCENT` | `value` | Adds `value%` of effective max HP as block. |
| `GAIN_MAX_HP` | `value` | Permanent battle max-HP increase and equal heal. |
| `GAIN_CHAKRA` | `value` | Adds chakra, clamped to max chakra. |
| `GAIN_MAX_CHAKRA` | `value` | Raises max chakra. |
| `LOSE_CHAKRA` | `value` | Removes chakra. |
| `DRAW` | `value` | Draws cards; reshuffles discard when needed. |
| `DISCARD` | `value` | Discards random cards. |
| `ADD_STATUS` | `key`, `stacks`, `duration`, `status_value`, `debuff` | Adds/refreshes a status. `duration: 0` is permanent for the battle. |
| `REMOVE_STATUS` | `key` | Removes a status. |
| `REMOVE_NEGATIVE` | — | Clears debuff statuses except blindness. |
| `CLEAR_CONTROL` | — | Clears stun/root/seal/paralyze/confuse/generic control. |
| `CONSUME_STATUS` | `key`, `max_units` | Consumes up to `max_units` stacks. |
| `AMPLIFY_STATUS` | `key`, `value` | Adds `floor(current * value / 100)` stacks; `50` means +50%. |
| `DISPEL` | `value` (`1` includes block) | Removes enemy buffs; optionally zeros block. |
| `LOSE_BLOCK` | `value` | Reduces target block. |
| `SUMMON_CLONE` | `value` | Adds shadow clones up to the current cap. |
| `RAISE_CLONE_CAP` | `value` | Raises the clone cap (hard cap 10). |
| `CONSUME_CLONES` | `value`, `chakra`, `heal` | Removes up to `value` clones; per-clone chakra/heal. |
| `REMOVE_CLONES` | `value` | Removes target clones (`0` = all). |
| `GAIN_NATURE` | `value` | Adds nature energy, auto-enters Sage Mode at 100. |
| `GAIN_BIJUU` | `value` | Adds bijuu rage. |
| `ADD_BLINDNESS` | `value` | Adds permanent blindness; no-op under Eternal Mangekyo. |
| `CLEAR_BLINDNESS` | — | Clears blindness. |
| `ENABLE_ETERNAL_MANGEKYO` | — | Permanently clears and immunizes blindness. |
| `SET_IZANAGI` | `duration` | Arms Izanagi lethal conversion. |
| `ADD_CARD` | `card_id`, `cost_override`, `exhaust` | Adds a card to hand. `exhaust: true` marks it temporary and defaults to cost 0. |
| `RETURN_FROM_DISCARD` | `key`, `flag` (`ID`/`TAG`) | Returns the first matching discard card to hand. |
| `COPY_LAST_CARD` | — | Adds a 0-cost temporary copy of the last played card. |
| `ZERO_COST_NEXT` | — | Makes the next card free. |
| `SET_FLAG` | `flag`, `value` | Stores a generic integer flag (e.g. `NEXT_CHAKRA`). |
| `SUMMON` | `card_id` | Summons another card's summon spec. |
| `DETONATE_STATUS` | `key`, `per_unit`, `max_units` | Consumes stacks and deals `per_unit * consumed`; `ignore_block` supported. |
| `NO_OP` | — | Explicit no-op. |

## Condition types

Conditions are evaluated against the effect's resolved target.

| Type | Fields | Meaning |
| :--- | :--- | :--- |
| `TARGET_HAS_STATUS` / `TARGET_HAS_BUFF` | `key`, `min` | Target has at least `min` stacks. |
| `SELF_HAS_STATUS` | `key`, `min` | Source has at least `min` stacks. |
| `TARGET_STATUS_AT_LEAST` | `key`, `min` | Same, for scaling/requirements. |
| `SELF_STATUS_AT_LEAST` | `key`, `min` | Source status stacks. |
| `CLONES_AT_LEAST` | `min` | Source clone count. |
| `SAGE_MODE`, `KCM`, `SIX_PATHS`, `MANGEKYO`, `ETERNAL_MANGEKYO`, `SUSANOO`, `FULL_SUSANOO`, `RINNEGAN` | — | Mode status checks. |
| `SELF_HP_BELOW_PERCENT` | `min` | HP is at or below `min%` of effective max. |
| `TARGET_HP_BELOW_PERCENT` | `min` | Target HP threshold. |
| `NATURE_AT_LEAST` / `BIJUU_AT_LEAST` | `min` | Special resource threshold. |
| `PLAYED_TYPE_THIS_TURN` | `key` (`TOOL`, `TAIJUTSU`, ...) | A card of that type was already played this turn (the current card is not counted until after resolution). |
| `PLAYED_TAG_THIS_TURN` | `key` | A tag was already played this turn. |
| `HAND_HAS_TAG` / `HAND_HAS_TYPE` | `key` | Hand contains a matching card. |
| `DODGED_THIS_TURN` | — | Player successfully dodged an attack this turn. |
| `TURN_AT_LEAST` | `min` | Turn number. |
| `TARGET_STUNNED_OR_ROOTED` | — | Target has stun/root/seal. |
| `CARD_HAS_TAG` / `CARD_TYPE` | `key` | The resolving card itself. |
| `SUMMON_ACTIVE_TAG` / `SUMMON_ACTIVE_CLAN` | `key` | An active summon matches. |
| `TARGET_BURN_OR_AMATERASU` | — | Burn/black flame present. |
| `SELF_HP_BELOW_HALF_OR_OPEN_GATE` | — | Low HP or `OPEN_GATE` status. |
| `ALWAYS` | — | Always true. |

All conditions accept `negate: true`.

## Cost rules

```json
{
  "type": "TARGET_HAS_STATUS",
  "key": "HIRAISHIN_MARK",
  "min": 1,
  "override": 0,
  "consume_status": "HIRAISHIN_MARK",
  "consume_stacks": 1
}
```

- `override` sets the cost; otherwise `delta` is added.
- `consume_clone: true` consumes one clone when the card is played.
- `consume_status` / `consume_stacks` consume target status stacks.
- Cost rules are evaluated before payment; the card is rejected if chakra is
  insufficient or a requirement fails.

## Status keys used by the engine

Engine hooks read these keys directly:

`BLOCK_RETENTION` (% of block kept at next turn), `CHAKRA_PER_TURN`,
`BLOCK_PER_TURN`, `DRAW_PER_TURN`, `HEAL_PER_TURN`, `SELF_DAMAGE_PER_TURN`,
`NATURE_PER_TURN`, `BIJUU_PER_TURN`, `ALL_DAMAGE_FLAT`, `TAIJUTSU_FLAT`,
`NINJUTSU_FLAT`, `DAMAGE_TAKEN_MULT` (percentage points), `ACCURACY` (percentage
points), `DODGE` (percentage points), `COUNTER_DAMAGE`, `REFLECT_PERCENT`,
`LOST_SANITY`, `CHEAT_DEATH`, `OPEN_GATE`, `SHARINGAN`, `CURSE`, `INTANGIBLE`,
`RAIN_CLOUD`, `CHARGE`, and the canonical keys in `include/naruto/Types.hpp`.
