-- The art ends on a slant, lower on the left, with the covers on plain ground under it.
return {
  edge = function(d)
    local left = d.rows - 4
    local right = d.rows - math.min(d.width * 0.075, d.height * 0.16)
    d:fill({0, left, d.width, right, d.width, d.height, 0, d.height}, "ground")
  end,
}
