# Last Fortress — Zombie D
35 transparent RGBA PNGs. Direction suffixes clockwise from screen up: n, ne, e, se, s, sw, w, nw.
sprites/ — 320 × 320 px. Draw at world position minus (160, 280) multiplied by sprite scale. Keep the same scale and anchor for all poses. Foot positions are approximate.
Walk: alternate walk_01 and walk_02. Attack: windup → slam → walk. Death: dead (shared).
effects/ — 1024 × 768 px. Place impact then spread at the same ground hit point, centered at (512,384). Scale separately from the character. The visible outer ring spans about 890 px horizontally. Apply damage once on slam.
