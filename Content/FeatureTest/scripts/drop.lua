-- Marks the drop when its box collider touches the floor.

function OnUpdate(dt)
	local floor = Tension.FindEntity("Floor")
	if floor ~= nil and Tension.AreColliding(entity, floor) then
		Tension.SetTag(entity, "Landed")
	end
end
