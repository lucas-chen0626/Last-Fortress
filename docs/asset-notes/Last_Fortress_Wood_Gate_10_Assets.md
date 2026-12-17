# Last Fortress wooden gate — 10 sprites

- 4 closed N/E/S/W, 4 open N/E/S/W, 2 destroyed EW/NS.
- N/E/S/W denotes outside, opening is opposite.
- RGBA 256×336, anchor (128,216), reference tile 96 px, scale = screen tile / 96.
- Logical footprint 1×1; visual span approximately 2 tiles, center opening 1 tile. Gate and wall overlap in the half-tile extensions. No wall link at gate edges.
- Sprites assembled from approved concept art, same post across all states. Vertical leaves are edge-on approximations, not independently rendered 3D models.
- For depth order sort by ground Y; vertical gate is one large sprite, so neighboring objects may need a different render order or split layers in-engine.
- Destroyed state is non-blocking per gameplay decision; no damage state.
- Included preview and connection test are composited images, not Allegro runtime tests.
