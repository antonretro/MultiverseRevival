# Semisolid audit

Every one-way / tile-placing platform object (Semi Solid 1021 with SubType 0-2, Island 1013, Mushroom Island 1019, River Bridge 1016, Solid 1027, Lift 6003, Sky Lift 6010) in every style x theme: the sample stage is drawn without and with the object and its top row must change pixels. Tool: `tests/semisolid_audit.cpp` (`build\mvr_semisolid_audit docs\semisolid_audit.md <data folders>`).

603 themes x 10 objects = 6030 checks; invisible: 0.


## Real levels

631 levels; 0 have one-way cells (semisolid tiles or platform tops) whose tile has no picture in the theme's tile sheet.
