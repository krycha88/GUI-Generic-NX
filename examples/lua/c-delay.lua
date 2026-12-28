-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

nx.bind("nawilzacz", 1, 1)
nx.bind("wilgotnosc", 2, 1)
nx.bind("wentylator", 3, 1, true)

local phase = "idle"

local function evaluate()
  local rh = nx.get("wilgotnosc", "humidity")
  local ok = nx.get("nawilzacz", "state") == true
             and rh ~= nil and rh > 55
  if not ok then
    if phase == "waiting" then nx.cancel("start") end
    phase = "idle"
  elseif phase == "idle" then
    if nx.after("start", 20000, function()
      local h = nx.get("wilgotnosc", "humidity")
      if nx.get("nawilzacz", "state") == true and h ~= nil and h > 55 then
        phase = "done"
        if nx.action("wentylator", "on") then
          nx.notify("Wentylator", "Polecenie włączenia dodano do kolejki.")
        end
      else
        phase = "idle"
      end
    end) then phase = "waiting" end
  end
end

nx.on("wilgotnosc", "change", evaluate)
nx.on("nawilzacz", "change", evaluate)
nx.on_start(evaluate)
