-- Names a spawned crate and steps it forward on later updates.

function OnCreate()
	Tension.SetTag(entity, "SpawnedCrate")
	local x, y, z = Tension.GetPosition(entity)
	Tension.SetPosition(entity, x, y, z + 1)
end

function OnUpdate(dt)
	local x, y, z = Tension.GetPosition(entity)
	Tension.SetPosition(entity, x + dt, y, z)
end
