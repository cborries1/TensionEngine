-- Keeps the camera behind and above the ball and looks at it.

local offsetX, offsetY, offsetZ = 0, 9, 11
local smoothing = 4.0
local target

function OnCreate()
	target = Tension.FindEntity("Player")
end

function OnUpdate(dt)
	if target == nil or not Tension.IsAlive(target) then
		return
	end

	local px, py, pz = Tension.GetPosition(target)
	local cx, cy, cz = Tension.GetPosition(entity)
	-- Exponential smoothing behaves the same at any frame rate.
	local t = 1 - math.exp(-smoothing * dt)
	cx = cx + (px + offsetX - cx) * t
	cy = cy + (py + offsetY - cy) * t
	cz = cz + (pz + offsetZ - cz) * t
	Tension.SetPosition(entity, cx, cy, cz)
	Tension.LookAt(entity, px, py, pz)
end
