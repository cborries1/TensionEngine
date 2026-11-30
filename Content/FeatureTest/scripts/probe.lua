-- Marks the probe while it overlaps the sensor trigger.

function OnUpdate(dt)
	local sensor = Tension.FindEntity("Sensor")
	if sensor ~= nil and Tension.IsTriggerOverlapping(entity, sensor) then
		Tension.SetTag(entity, "Inside")
	end
end
