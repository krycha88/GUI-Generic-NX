-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Dotknij temperatury lub światła. Symulacja nie steruje przekaźnikiem.
nx.tft_page(1, "Dom")
nx.tft_tile("temp", 1, 1, "Temperatura", "temperature")
nx.tft_tile("hum", 1, 2, "Wilgotność", "humidity")
nx.tft_tile("light", 1, 3, "Światło", "light")
nx.tft_tile("power", 1, 4, "Moc", "power")

local readings = {22, 27, 16}
local index = 1
local function showTemperature()
  local t = readings[index]
  local label, color = "Komfort", "ok"
  if t < 18 then label, color = "Chłodno", "info" end
  if t > 25 then label, color = "Ciepło", "warn" end
  nx.tft_set("temp", t .. " °C " .. label, "", color)
end

local light = false
local function showLight()
  nx.tft_set("light", light and "Włączone" or "Wyłączone", "", light and "warn" or "offline")
  nx.tft_set("power", light and 1250 or 1240, "W")
end

nx.tft_set("hum", 48, "%", "info")
showTemperature()
showLight()
nx.on_tap("temp", function()
  index = index % #readings + 1
  showTemperature()
end)
nx.on_tap("light", function()
  light = not light
  showLight()
end)
