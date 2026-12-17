# Last Fortress wooden wall v4 — optional N–S link trial
5 RGBA PNGs, 128×144, ground anchor (64,124), tile reference 96px. Scale all sprites by tileScreenPx/96. Four V3 sprites unchanged. N–S connector derived from existing wood panel texture, a narrow depth-aligned test sprite.
One link per adjacent live pair; draw E–W at midpoint, before posts of same row; N–S at midpoint, after northern post and before southern post (sort by world ground Y). Remove links when either endpoint is destroyed. N–S can be disabled if occluded. No damaged sprite.
Software composite tested with all 16 masks at 32px/tile; no Allegro runtime test.
