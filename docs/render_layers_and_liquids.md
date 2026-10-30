# Scene layers and liquid rendering

## Original evidence

- 2019 MapObjectSemiSolid::vfunction9, 0x005f6b50: top pieces use priority 15; body pieces use priority 14.
- 2019 MapObjectWaterBase::vfunction9, 0x00638090: one row of surface tiles, then body tiles.
- Demo BgLiquidBase draw, 0x0060c820: Liquid sheet water surface frames 1-4, body 17-20; poison 33-36 / 49-52; lava 65-68 / 81-84. Animation uses four phases, 20 ticks per phase, with a horizontal phase offset for classic animation.
- Demo BgLiquidBase rectangle, 0x0060ce80: liquid height is measured upward from the bottom of the stage; swim boundary is eight pixels below the top of the surface tile.

## Revival implementation

Platforms submit all bodies before top pieces. Liquids use the theme LiquidSprite inheritance; packages without Liquid images fall back to their tile art. Pool cells are merged before drawing, so overlapping pool definitions cannot repeat wave crests inside one continuous pool. Terrain covers the liquids; actors remain readable above them. This overall grouping and overlap normalization are reconstruction choices, not a complete reproduction of the original render queue.

The editor Layers inspector lists front-to-back categories, visibility checkboxes, Show all, selection locks, stage controls and the object list. Visibility is an editor preference, never a level-format change. Play-test always draws every category. Liquid height is editable in stage properties.

## Verification

The dedicated scene harness passed 29 checks: existing editor interactions; all nine visibility checkboxes; actual rendered-scene change when hiding liquids; visibility filters bypassed in play-test; and a pixel check for white surface crests without repeated white crests in the body. A real rendered fixture includes overlapping semi-solids and overlapping pools. This does not claim that the broader legacy editor test suite passed.
