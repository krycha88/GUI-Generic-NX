-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Dotknij temperatury, aby zmienić kolor odczytu.
nx.tft_page(1, "Salon")
nx.tft_tile("room", 1, 1, "Temperatura", "temperature")
nx.tft_set("room", 22.5, "°C", "ok")
local blue = false
nx.on_tap("room", function()
  blue = not blue
  nx.tft_set("room", 22.5, "°C", blue and "info" or "ok")
end)
