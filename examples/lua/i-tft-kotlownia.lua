-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Dotknij kafelka Pompa, aby zmienić jej stan na ekranie. Symulacja nie steruje przekaźnikiem.
nx.tft_page(1, "Kotłownia")
nx.tft_tile("temp", 1, 1, "Piec", "temperature")
nx.tft_tile("pump", 1, 2, "Pompa", "power")
nx.tft_tile("water", 1, 3, "CWU", "temperature")
nx.tft_tile("fuel", 1, 4, "Paliwo")
nx.tft_set("temp", 62, "°C", "ok")
nx.tft_set("water", 48, "°C", "info")
nx.tft_set("fuel", 19, "%", "warn")
local running = true
local function showPump()
  nx.tft_set("pump", running and "WŁ." or "WYŁ.", "", running and "ok" or "offline")
end
showPump()
nx.on_tap("pump", function()
  running = not running
  showPump()
end)
