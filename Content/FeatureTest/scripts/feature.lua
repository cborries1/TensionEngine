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

	-- Input reads as released when the host gives the scene no input (headless).
	if not Tension.IsKeyDown("Space") and not Tension.IsKeyPressed("A") and not Tension.IsKeyReleased("Escape")
		and not Tension.IsMouseDown("Left") and not Tension.IsMousePressed(1) and not Tension.IsMouseReleased("Middle") then
		Tension.CreateEntity("SawInput")
	end
	local mx, my = Tension.GetMousePosition()
	local dx, dy = Tension.GetMouseDelta()
	MarkRead("MouseRead", mx, my, Tension.GetScroll() + dx + dy)

	local width, height = Tension.GetScreenSize()
	MarkRead("ScreenRead", width, height, Tension.GetTime())
	Tension.Log("feature", "log", 1, true)
	print("feature print", 2)
	Tension.DrawText("Score 10", 20, 30, 28, 1, 1, 1, 1, 0.5)
	Tension.DrawRect(10, 10, 100, 20, 0, 0, 0, 0.5)
	Tension.PlaySound("missing.wav", 0.5, false)

	local facing = Tension.CreateEntity("Facing")
	Tension.SetRotation(facing, 0, math.pi / 2, 0)
	local fx, fy, fz = Tension.GetForward(facing)
	MarkRead("ForwardRead", fx, fy, fz)
	local rx, ry, rz = Tension.GetRight(facing)
	MarkRead("RightRead", rx, ry, rz)
	local ux, uy, uz = Tension.GetUp(facing)
	MarkRead("UpRead", ux, uy, uz)
	Tension.SetPosition(facing, 0, 0, 0)
	Tension.LookAt(facing, 0, 0, -10)
	local lx, ly, lz = Tension.GetForward(facing)
	MarkRead("LookRead", lx, ly, lz)

	local painted = Tension.CreateEntity("Painted")
	Tension.SetColor(painted, 0.2, 0.4, 0.6, 0.8)
	Tension.SetEmissive(painted, 1, 2, 3)
	Tension.SetMaterial(painted, 0.7, 0.3)
	local cr, cg, cb, ca = Tension.GetColor(painted)
	MarkRead("ColorRead", cr, cg, cb + ca)

	local lamp = Tension.FindEntity("Lamp")
	if lamp ~= nil then
		Tension.SetLightColor(lamp, 0.1, 0.9, 0.2)
		Tension.SetLightIntensity(lamp, 7)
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
