-- A map's contour lines over the ground, each level of a few hills traced cell by cell.

-- Hills in shares of the window: where, how high, and how far they reach.
local hills = {
  {x = 0.10, y = -0.05, up = 1.0, reach = 0.55},
  {x = 0.72, y = 0.18, up = -0.7, reach = 0.42},
  {x = 0.86, y = 1.05, up = 1.0, reach = 0.50},
  {x = 0.30, y = 0.88, up = -0.76, reach = 0.38},
  {x = 0.52, y = 0.52, up = 0.35, reach = 0.30},
}
local step = 0.11
local cell = 12

local function height(x, y, wide)
  local sum = 0.25 * x / wide + 0.1 * y
  for _, hill in ipairs(hills) do
    local dx, dy = (x - hill.x * wide), y - hill.y
    sum = sum + hill.up * math.exp(-(dx * dx + dy * dy) / (hill.reach * hill.reach))
  end
  return sum
end

return {
  ground = function(d)
    local wide = d.width / d.height
    local columns, rows = math.ceil(d.width / cell), math.ceil(d.height / cell)
    local heights = {}
    for row = 0, rows do
      local line = {}
      for column = 0, columns do
        line[column] = height(column * cell / d.height, row * cell / d.height, wide)
      end
      heights[row] = line
    end
    for row = 0, rows - 1 do
      for column = 0, columns - 1 do
        local a, b = heights[row][column], heights[row][column + 1]
        local c, e = heights[row + 1][column + 1], heights[row + 1][column]
        local low, high = math.min(a, b, c, e), math.max(a, b, c, e)
        for level = math.ceil(low / step), math.floor(high / step) do
          local at = level * step
          local x, y = column * cell, row * cell
          local spots = {}
          local function cross(from, to, x1, y1, x2, y2)
            if (from < at) ~= (to < at) then
              local t = (at - from) / (to - from)
              spots[#spots + 1] = x1 + (x2 - x1) * t
              spots[#spots + 1] = y1 + (y2 - y1) * t
            end
          end
          cross(a, b, x, y, x + cell, y)
          cross(b, c, x + cell, y, x + cell, y + cell)
          cross(c, e, x + cell, y + cell, x, y + cell)
          cross(e, a, x, y + cell, x, y)
          if #spots == 4 then
            d:line(spots, 1.1, "ink", 0.15)
          end
        end
      end
    end
  end,
}
