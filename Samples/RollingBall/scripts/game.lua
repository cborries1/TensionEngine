-- Places the coins, keeps score, draws the interface, and handles restart and quit.

local spots = {
	{-8, -8}, {-4, -8}, {0, -8}, {4, -8}, {8, -8},
	{-8, 0}, {8, 0},
	{-8, 8}, {-4, 8}, {0, 8}, {4, 8}, {8, 8},
	{0, -3}, {-3, 3}, {3, 3},
}

local coins = {}
local startTime = 0
local finishTime = nil

function OnCreate()
	for _, spot in ipairs(spots) do
		local coin = Tension.SpawnPrefab("Coin")
		Tension.SetPosition(coin, spot[1], 0.9, spot[2])
		table.insert(coins, coin)
	end
	startTime = Tension.GetTime()
	print("Collect all " .. #coins .. " coins!")
end

local function Collected()
	local count = 0
	for _, coin in ipairs(coins) do
		if not Tension.IsAlive(coin) then
			count = count + 1
		end
	end
	return count
end

function OnUpdate(dt)
	if Tension.IsKeyPressed("R") then
		Tension.LoadScene("main.tscene")
	end
	if Tension.IsKeyPressed("Escape") then
		Tension.Quit()
	end

	local collected = Collected()
	local now = Tension.GetTime()
	if collected == #coins and finishTime == nil then
		finishTime = now - startTime
		Tension.PlaySound("sounds/win.wav", 0.8)
	end

	local width, height = Tension.GetScreenSize()
	local scale = height / 720

	-- Score panel in the top-left corner.
	Tension.DrawRect(16 * scale, 16 * scale, 250 * scale, 88 * scale, 0, 0, 0, 0.45)
	Tension.DrawText("Coins  " .. collected .. " / " .. #coins, 32 * scale, 26 * scale, 30 * scale, 1, 0.85, 0.3, 1)
	local elapsed = finishTime or (now - startTime)
	Tension.DrawText(string.format("Time   %.1f s", elapsed), 32 * scale, 62 * scale, 24 * scale, 1, 1, 1, 0.9)

	if finishTime ~= nil then
		Tension.DrawText("You got them all!", width / 2, height * 0.38, 64 * scale, 1, 0.9, 0.35, 1, 0.5)
		Tension.DrawText("Press R to play again", width / 2, height * 0.38 + 80 * scale, 28 * scale, 1, 1, 1, 0.9, 0.5)
	else
		Tension.DrawText("WASD / arrows to roll    Space to jump    R to restart    Esc to quit",
			width / 2, height - 44 * scale, 20 * scale, 1, 1, 1, 0.75, 0.5)
	end
end
