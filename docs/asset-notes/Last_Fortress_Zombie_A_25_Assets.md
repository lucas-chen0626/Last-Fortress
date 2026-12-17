# Last Fortress — Zombie A
25 transparent RGBA sprites (160 × 160), anchor (80,132), tile reference 96 px.
Render scale = current tile size / 96. Use identical anchor for all states.
Walk 01/02 alternate; idle uses walk 01. Attack shows the attack frame then returns to idle/walk. Fast zombies can reuse these sprites with a shorter walk frame duration. Dead is shared across directions. Hurt can use a runtime tint.
All directions follow screen compass; N faces away, S faces viewer. Suggested timing is not tied to gameplay damage timing.
Known limitations: original W/NW and NE/E are similar; 2-frame walk is stylized; manually estimated feet anchors; no Allegro runtime test.
