-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Skrypt dodaje stronę z bieżącą temperaturą. Powyżej 25 °C odczyt zmienia kolor.
-- W nx.bind podmień numer i token czujnika temperatury na wartości z zakładki Kanały.
nx.bind("sensor", 1, 1, false)

nx.tft_page(1, "Salon")
nx.tft_tile("room_temp", 1, 1, "Temperatura", "temperature")
local function showTemperature()
  local t = nx.get("sensor", "temperature")
  nx.tft_set("room_temp", t, "°C", t and t > 25 and "warn" or "ok")
end
nx.on_start(showTemperature)
nx.on("sensor", "change", showTemperature)
