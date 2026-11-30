-- Adds a box, then a sphere, then a capsule, and removes each collider on the following update.

local phase = 0

function OnCreate()
	Tension.AddRigidBody(entity, "static")
	Tension.AddBoxCollider(entity, 1, 2, 3, 0.1, 0.2, 0.3, 0.4, 0.5, false)
	phase = 1
end

function OnUpdate(dt)
	if phase == 1 then
		Tension.RemoveBoxCollider(entity)
		Tension.AddSphereCollider(entity, 0.45, 0.1, 0.2, 0.3, 0.15, 0.25, true)
		phase = 2
	elseif phase == 2 then
		Tension.RemoveSphereCollider(entity)
		Tension.AddCapsuleCollider(entity, 0.2, 1.25, 0.05, 0.15, 0.25, 0.35, 0.45, false)
		phase = 3
	elseif phase == 3 then
		Tension.RemoveCapsuleCollider(entity)
		phase = 4
	end
end
