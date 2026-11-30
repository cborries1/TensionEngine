#include <cstdint>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>

#import <Cocoa/Cocoa.h>

bool PresentCocoaPixels(void* glfwWindow, const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height)
{
	if (glfwWindow == nullptr || rgba == nullptr || width == 0 || height == 0)
		return false;

	NSWindow* window = glfwGetCocoaWindow(static_cast<GLFWwindow*>(glfwWindow));
	if (window == nil)
		return false;

	NSView* view = [window contentView];
	if (view == nil)
		return false;

	const NSInteger bytesPerRow = static_cast<NSInteger>(width) * 4;
	NSBitmapImageRep* representation = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil
																			   pixelsWide:static_cast<NSInteger>(width)
																			   pixelsHigh:static_cast<NSInteger>(height)
																			bitsPerSample:8
																		  samplesPerPixel:4
																				 hasAlpha:YES
																				 isPlanar:NO
																		   colorSpaceName:NSCalibratedRGBColorSpace
																			  bytesPerRow:bytesPerRow
																			 bitsPerPixel:32];
	if (representation == nil)
		return false;

	unsigned char* destination = [representation bitmapData];
	const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
	for (std::size_t index = 0; index < byteCount; ++index)
		destination[index] = rgba[index];

	NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(width, height)];
	[image addRepresentation:representation];
	view.wantsLayer = YES;
	view.layer.contents = image;
	return true;
}
