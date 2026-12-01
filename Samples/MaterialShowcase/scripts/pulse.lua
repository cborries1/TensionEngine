-- Pulses this sphere's glow. Emissive values above 1 bloom.

local baseR, baseG, baseB

function OnCreate()
	local r, g, b = Tension.GetColor(entity)
	baseR, baseG, baseB = r, g, b
end

function OnUpdate(dt)
	local x = Tension.GetPosition(entity)
	local strength = 1.5 + math.sin(Tension.GetTime() * 2 + x) * 1.2
	if x < 0 then
		Tension.SetEmissive(entity, 0.4 * strength, 2.5 * strength, 8 * strength)
	else
		Tension.SetEmissive(entity, 8 * strength, 1.2 * strength, 0.3 * strength)
	end
end
