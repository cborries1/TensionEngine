-- Replaces this entity when it is destroyed.

function OnDestroy()
	local replacement = Tension.CreateEntity("Replacement")
	Tension.SetPosition(replacement, 9, 8, 7)
end
