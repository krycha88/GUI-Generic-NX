-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Dotknij produkcji, aby przełączyć symulację między dniem a nocą.
nx.tft_page(1, "Energia")
nx.tft_tile("pv", 1, 1, "Produkcja", "power")
nx.tft_tile("home", 1, 2, "Dom", "power")
nx.tft_tile("grid", 1, 3, "Sieć", "power")
nx.tft_tile("flow", 1, 4, "Kierunek")
local day = true
local function balance()
  local pv, home = day and 3600 or 0, 1240
  local grid = home - pv
  local color = grid < 0 and "ok" or "warn"
  nx.tft_set("pv", pv, "W", "info")
  nx.tft_set("home", home, "W")
  nx.tft_set("grid", grid < 0 and -grid or grid, "W", color)
  nx.tft_set("flow", grid < 0 and "Do sieci" or "Z sieci", "", color)
end
balance()
nx.on_tap("pv", function()
  day = not day
  balance()
end)
