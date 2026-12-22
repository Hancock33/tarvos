/* -----------------------------------------------------
This source code is public domain ( CC0 )
The code is provided as-is without limitations, requirements and responsibilities.
Creators and contributors to this source code are provided as a token of appreciation
and no one associated with this source code can be held responsible for any possible
damages or losses of any kind.

Original file creator:  Teagan Chouinard (GLFW)
Contributors:
Niko Kauppi (Code maintenance)
----------------------------------------------------- */

#include "BUILD_OPTIONS.h"
#include "Platform.h"

#include "Window.h"
#include "Shared.h"
#include "Renderer.h"

#include <cstdlib>
#include <iostream>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>



void VulkanWindow::_InitOSWindow()
{
}


void VulkanWindow::_DeInitOSWindow()
{
}

void VulkanWindow::_UpdateOSWindow()
{
}

void VulkanWindow::_InitOSSurface()
{

	if ( !SDL_Vulkan_CreateSurface( (SDL_Window*)window, _renderer->GetVulkanInstance(), nullptr, &_surface ) ){
		std::cerr << "Vulkan: SDL could not create the window surface: " << SDL_GetError() << std::endl;
		std::exit( -1 );
	}
}

