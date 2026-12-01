#version 450

layout(location = 0) out float oMask;

// Marks selected geometry for the editor outline.
void main()
{
	oMask = 1.0;
}
