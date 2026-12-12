# The map's HM3W header at a save

Part of the [map editor](../editor.md), its [map-file codecs](codecs.md).

A `.w3m` or `.w3x` starts with a 512-byte header before its MPQ archive: the map's name, flags and number of user
slots, which a map list reads without opening the archive. World Editor 1.29.2 writes it fresh at every save from the
map's current properties. The editor does the same: `W3Map_Save` writes the header from `war3map.w3i`, for a map it
opened as for a new one, so a map renamed in Map Properties (or with the AI bridge's `ed_mapinfo name`), given
players in the Scenario dialog or flags by the melee rule, and saved, shows its new name, flags and player count.

**Before (until 2026-12-12)** the header of an opened map was written back as it was read (`w3MapDoc_t.prefix`):
after a rename and a save the header still named the old map, with the old flags and player count, while
`war3map.w3i` held the new ones. Only New Map's map got a header of its own, and it counted every player rather than
the user slots, which only its single user player made right.

## Layout

| Offset | Size | What World Editor writes |
|---|---|---|
| 0 | 4 | `HM3W` |
| 4 | 4 | zero |
| 8 | name's length + 1 | the map's name as its text, NUL-terminated: `war3map.w3i`'s name field, a `TRIGSTR_` reference resolved through `war3map.wts` (`W3_TextOf`) |
| after the name | 4 | `war3map.w3i`'s flags (`common/mapinfo.h`, `w3_props.h`) |
| then | 4 | the user slots: `war3map.w3i`'s players of type 1 (`kPlayerTypeHuman`), not every player |
| to 511 | | zeros |
| 512 | | the archive, `MPQ\x1a` |

All 337 maps of the 1.29.2 install (the 187 under `Maps/` and the 150 campaign maps in `War3Local.mpq`, `War3x.mpq`
and `War3xLocal.mpq`) hold exactly this, checked field by field against their own `war3map.w3i` (2026-12-12). The
count is the trap: it equals the whole player table in only 188 of them; the other 149 (campaigns, and scenarios
such as `(4)WarChasers.w3m` with four users and one computer) count only the user slots.

## The rule

| The map as read | What a save writes before the archive |
|---|---|
| An HM3W header, `war3map.w3i` decoded | A fresh header from `war3map.w3i` (`W3Map_Header`), whatever the old one held |
| An HM3W header, `war3map.w3i` kept as read | The header as read: no edit can change the fields it copies (the editor refuses to edit a `w3i` it keeps raw) |
| An HM3W header, the name a `TRIGSTR_` reference no decoded `war3map.wts` holds | The header as read, logged (`W3Map_Save: the map's name ... is in no war3map.wts read`), rather than the reference as the name |
| No header (a bare archive, as the generated test maps are) | No header, as before. World Editor does not write such maps; whether it adds a header when it saves one is not checked (TODO) |
| Anything else before the archive (no `HM3W`) | Those bytes as read |

A save that changes no file still writes the map back byte for byte (`ed_doc.c`), header included. A name longer
than the 495 bytes the header holds is cut (TODO: World Editor's behaviour is not known; the longest of the install's
names has 34 bytes).

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_mapdoc.c`, `.h` | `W3Map_Header` (the bytes), `W3Map_FreshHeader` (the rule above), `W3Map_Save` (writes the header it chose), `W3MAP_HEADER` |
| `games/warcraft-3/common/w3_newmap.c` | New Map's document gets its header from `W3Map_Header` too |

## Checks

- `editor_header.*` in `make test-commands` (`games/warcraft-3/tests/test_editor_header.c`), in both editions. The
  pathing fixture map (two users and a computer) behind a header in World Editor's form, written from its own
  `war3map.w3i`: saved unchanged, the header comes back byte for byte; an author edit lets the melee rule take the
  melee flag off, and the header's flags follow; renamed, given a user and a computer player and (The Frozen Throne)
  a water tint, the header holds the new name, the flags and one more user slot. New Map's map, whose name is
  `TRIGSTR_001`, renamed and saved: the header holds the text. A bare fixture map renamed and saved still starts
  with its archive. Before the fix 10 of its 206 assertions failed.
- `wc3_mapcodec.hm3w_header_is_kept_on_save` in `make test-wc3-engine`: World Editor's header for the codec
  fixture's `war3map.w3i` comes back identical through `W3Map_Save`.
- `tools/oww.py roundtrip` over the 1.29.2 install: 337 maps, every saved copy's header the map's own byte for byte,
  now that it is written from `war3map.w3i` ([codecs](codecs.md)). Counting every player instead of the user slots
  makes 149 of them differ.
