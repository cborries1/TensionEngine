-- Rolls the ball with WASD or the arrow keys. Space jumps when the ball is on the ground.

local push = 18.0       -- force while a key is held
local jumpImpulse = 5.5
local maxSpeed = 9.0

local function OnGround()
	local x, y, z = Tension.GetPosition(entity)
	-- Start just below the ball so the ray does not hit the ball itself.
	local hit = Tension.Raycast(x, y - 0.55, z, 0, -1, 0, 0.15)
	return hit ~= nil
end

function OnCreate()
	Tension.SetAngularDamping(entity, 0.4)
end

function OnUpdate(dt)
	local fx, fz = 0, 0
	if Tension.IsKeyDown("W") or Tension.IsKeyDown("Up") then fz = fz - 1 end
	if Tension.IsKeyDown("S") or Tension.IsKeyDown("Down") then fz = fz + 1 end
	if Tension.IsKeyDown("A") or Tension.IsKeyDown("Left") then fx = fx - 1 end
	if Tension.IsKeyDown("D") or Tension.IsKeyDown("Right") then fx = fx + 1 end

	local vx, vy, vz = Tension.GetLinearVelocity(entity)
	local speed = math.sqrt(vx * vx + vz * vz)
	if speed < maxSpeed then
		Tension.AddForce(entity, fx * push, 0, fz * push)
	end

	if Tension.IsKeyPressed("Space") and OnGround() then
		Tension.AddImpulse(entity, 0, jumpImpulse, 0)
		Tension.PlaySound("sounds/jump.wav", 0.6)
	end

	-- Fell off the world: put the ball back.
	local x, y, z = Tension.GetPosition(entity)
	if y < -10 then
		Tension.SetPosition(entity, 0, 2, 0)
		Tension.SetLinearVelocity(entity, 0, 0, 0)
	end
end
