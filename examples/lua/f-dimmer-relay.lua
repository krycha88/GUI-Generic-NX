-- SPDX-FileCopyrightText: 2026 krycha88
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Podmień numery kanałów i tokeny na wartości z zakładki Kanały.
nx.bind("d1", 1, 1, false)
nx.bind("d2", 2, 1, false)
nx.bind("d3", 3, 1, false)
nx.bind("d4", 4, 1, false)
nx.bind("d5", 5, 1, false)
nx.bind("d6", 6, 1, false)
nx.bind("d7", 7, 1, false)
nx.bind("x", 8, 1, true)

local dimmers = {"d1", "d2", "d3", "d4", "d5", "d6", "d7"}
local previous = {}

local function sync()
  local changed, on, missing = false, false, false
  for i = 1, #dimmers do
    local state = nx.get(dimmers[i], "state")
    if previous[i] ~= state then
      previous[i] = state
      changed = true
    end
    if state then on = true elseif state == nil then missing = true end
  end
  if not changed or (missing and not on) then return end
  if nx.get("x", "state") ~= on then
    nx.action("x", on and "on" or "off")
  end
end

nx.on_start(sync)
for i = 1, #dimmers do
  nx.on(dimmers[i], "change", sync)
end
