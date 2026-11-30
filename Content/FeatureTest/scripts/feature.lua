-- Drives the feature scene and records each scripting call that returns a value.

local fired = false

local function MarkRead(name, x, y, z)
	local marker = Tension.CreateEntity(name)
	if x ~= nil and y ~= nil and z ~= nil then
		Tension.SetPosition(marker, x, y, z)
	end
end

function OnCreate()
	local id, hx, hy, hz, nx, ny, nz, distance = Tension.Raycast(0, 2, 0, 0, 0, -1, 10)
	if id ~= nil then
		local hit = Tension.CreateEntity("RayHit")
		if Tension.GetTag(id) == "Wall" then
			Tension.CreateEntity("SawWall")
		end
		if distance ~= nil and ny ~= nil and nz ~= nil then
			Tension.SetPosition(hit, distance, ny, nz)
		end
		MarkRead("RayPoint", hx, hy, hz)
	end

	local created = Tension.CreateEntity("ApiCreated")
	if Tension.IsAlive(created) then
		Tension.CreateEntity("SawAlive")
	end

	local found = Tension.FindEntity("ApiCreated")
	if found ~= nil then
		Tension.CreateEntity("SawFound")
	end

	Tension.SetPosition(found, 1, 2, 3)
	local x, y, z = Tension.GetPosition(found)
	MarkRead("PositionRead", x, y, z)

	Tension.SetRotation(found, 0, 0.4, 0)
	local rx, ry, rz = Tension.GetRotation(found)
	MarkRead("RotationRead", rx, ry, rz)

	Tension.SetScale(found, 2, 3, 4)
	local sx, sy, sz = Tension.GetScale(found)
	MarkRead("ScaleRead", sx, sy, sz)

	Tension.SetTag(found, "Renamed")
	if Tension.GetTag(found) == "Renamed" then
		Tension.CreateEntity("SawTag")
	end

	local body = Tension.CreateEntity("ApiBody")
	Tension.AddRigidBody(body, "dynamic")
	if Tension.GetBodyType(body) == "dynamic" then
		Tension.CreateEntity("SawDynamic")
	end
	Tension.SetBodyType(body, "kinematic")

	Tension.SetMass(body, 4)
	local mass = Tension.GetMass(body)
	if mass ~= nil and math.abs(mass - 4) < 0.001 then
		Tension.CreateEntity("SawMass")
	end
	Tension.SetLinearDamping(body, 0.2)
	Tension.SetAngularDamping(body, 0.3)
	Tension.SetGravityEnabled(body, false)
	Tension.SetRotationLocked(body, true)

	Tension.SetLinearVelocity(body, 1, 2, 3)
	local vx, vy, vz = Tension.GetLinearVelocity(body)
	MarkRead("LinearProof", vx, vy, vz)

	Tension.SetAngularVelocity(body, 0.1, 0.2, 0.3)
	local ax, ay, az = Tension.GetAngularVelocity(body)
	MarkRead("AngularProof", ax, ay, az)

	local stripped = Tension.CreateEntity("Stripped")
	Tension.AddRigidBody(stripped, "dynamic")

	local pusher = Tension.FindEntity("Pusher")
	if pusher ~= nil then
		Tension.AddImpulse(pusher, 0, 4, 0)
		Tension.AddForce(pusher, 120, 0, 0)
	end

	local gx, gy, gz = Tension.GetGravity()
	MarkRead("GravityRead", gx, gy, gz)
	if gy ~= nil and math.abs(gy + 4) < 0.02 then
		Tension.SetGravity(0, -5, 0)
	end

end

function OnUpdate(dt)
	if fired then
		return
	end
	fired = true

	local template = Tension.FindEntity("Template")
	if template ~= nil then
		local copy = Tension.SpawnEntity(template)
		if copy ~= nil then
			Tension.SetTag(copy, "SpawnedCopy")
		end
	end

	Tension.SpawnPrefab("Crate")

	local sacrifice = Tension.FindEntity("Sacrifice")
	if sacrifice ~= nil then
		Tension.DestroyEntity(sacrifice)
	end

	local stripped = Tension.FindEntity("Stripped")
	if stripped ~= nil then
		Tension.RemoveRigidBody(stripped)
	end

	local late = Tension.FindEntity("Late")
	if late ~= nil then
		Tension.SetScript(late, [=[
function OnCreate()
	Tension.SetPosition(entity, 6, 0, 0)
end
function OnUpdate(dt)
	Tension.SetTag(entity, "Scripted")
end
]=])
	end
end
