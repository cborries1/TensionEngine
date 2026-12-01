-- Spins and bobs. Touching the player collects the coin.

local spin = 2.5
local baseY
local player

function OnCreate()
	local x, y, z = Tension.GetPosition(entity)
	baseY = y
	player = Tension.FindEntity("Player")
end

function OnUpdate(dt)
	local x, y, z = Tension.GetPosition(entity)
	local rx, ry, rz = Tension.GetRotation(entity)
	Tension.SetRotation(entity, rx, ry + spin * dt, rz)
	Tension.SetPosition(entity, x, baseY + math.sin(Tension.GetTime() * 3 + x) * 0.15, z)

	if player ~= nil and Tension.IsTriggerOverlapping(entity, player) then
		Tension.PlaySound("sounds/coin.wav", 0.7)
		Tension.DestroyEntity(entity)
	end
end
