-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Ustaw miasto i współrzędne wysyłane do Open-Meteo.
-- Bezpłatne API do użytku niekomercyjnego https://open-meteo.com/en/terms
local page, city = 2, "Kraków"
local lat, lon = "50.06", "19.94"
local days = {'Pn','Wt','Śr','Cz','Pt','So','Nd'}
local url = "https://api.open-meteo.com/v1/forecast?latitude=" .. lat .. "&longitude=" .. lon
  .. "&current=temperature_2m,relative_humidity_2m,wind_speed_10m,weather_code"
  .. "&daily=temperature_2m_max,weather_code&forecast_days=5&timezone=auto&timeformat=unixtime"
nx.tft_page(page, "Open-Meteo")

local function icon(n)
  if n == 0 then return "sun" end
  if n <= 2 then return "partly" end
  if n == 3 then return "cloud" end
  if n == 45 or n == 48 then return "fog" end
  if n >= 95 then return "storm" end
  if (n >= 71 and n <= 77) or n == 85 or n == 86 then return "snow" end
  return "rain"
end

local function update(status, body)
  if status ~= 200 or not body then return end
  local data = nx.json_decode(body)
  if not data or not data.current or not data.daily or not data.utc_offset_seconds then return end
  local c, d = data.current, data.daily
  if not c.temperature_2m or not c.relative_humidity_2m or not c.wind_speed_10m or not c.weather_code then return end
  if not d.time or not d.temperature_2m_max or not d.weather_code then return end
  local forecast = {}
  for i = 2, 5 do
    local t, n = d.temperature_2m_max[i], d.weather_code[i]
    if not d.time[i] or not t or not n or t < -100 or t > 100 then return end
    local day = (d.time[i] + data.utc_offset_seconds) // 86400
    forecast[i-1] = {day=days[(day+3)%7+1], temperature=t, icon=icon(n)}
  end
  local t, h, w = c.temperature_2m, c.relative_humidity_2m, c.wind_speed_10m
  if t < -100 or t > 100 or h < 0 or h > 100 or w < 0 or w > 500 then return end
  nx.tft_weather(page, {city=city, temperature=t, humidity=h, wind=w,
    icon=icon(c.weather_code), forecast=forecast})
  return true
end

local function refresh()
  local function done(status, body, reason)
    local ok = update(status, body)
    if ok then
      nx.log("TFT: pogoda odświeżona")
    elseif not status then
      nx.log("TFT: nie zlecono zapytania")
    elseif status == 200 then
      nx.log("TFT: nieprawidłowa prognoza")
    else
      nx.log("TFT: HTTP " .. status .. (reason and " " .. reason or ""))
    end
    if not nx.after("weather", ok and 1800000 or 60000, refresh) then nx.log("TFT: timer") end
  end
  if not nx.http(url, nil, done) then done() end
end
nx.on_start(refresh)
