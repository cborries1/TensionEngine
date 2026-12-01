-- Circles the camera slowly around the spheres. Hold Space to pause.

local radius = 11
local height = 5.5
local speed = 0.15
local angle = 0

function OnUpdate(dt)
	if not Tension.IsKeyDown("Space") then
		angle = angle + speed * dt
	end
	Tension.SetPosition(entity, math.sin(angle) * radius, height, math.cos(angle) * radius)
	Tension.LookAt(entity, 0, 1, 0)

	local width, screenHeight = Tension.GetScreenSize()
	Tension.DrawText("Material Showcase", 24, 20, 30, 1, 1, 1, 0.95)
	Tension.DrawText("Rows: plastic, metal, gold.  Roughness increases left to right.  Hold Space to stop the camera.",
		24, 58, 18, 1, 1, 1, 0.7)
end
