// apptwo.cpp : Defines the entry point for the application.
//

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <vector>
#include <string>
#include <fstream>
#include "apptwo.h"
#include <filesystem>

using namespace std;

int main(int argc, char* argv[])
{
	// open a window that vulkan can read to
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		cerr << "SDL failed to start: " << SDL_GetError() << "\n";
		return 1;
	}

	SDL_Window* window = SDL_CreateWindow("Kuko", 800, 600, SDL_WINDOW_VULKAN);
	if (!window)
	{
		cerr << "Window failed:" << SDL_GetError() << "\n";
		return 1;
	}


	// ------------------ part 0 ------------------
	uint32_t version = 0;
	vkEnumerateInstanceVersion(&version);

	// version number
	cout << "API version: "
		<< VK_API_VERSION_MAJOR(version) << "."
		<< VK_API_VERSION_MINOR(version) << "."
		<< VK_API_VERSION_PATCH(version) << endl;

	// ------------------ part 1 ------------------
	// say which vulkan do we have 
	VkApplicationInfo app{};
	app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	app.apiVersion = VK_API_VERSION_1_4;

	// Ask SDL which versions Vulkan needs to draw into a window
	Uint32 extensionCount = 0;
	const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);

	// describe the instance we want
	VkInstanceCreateInfo info{};
	info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	info.pApplicationInfo = &app;
	info.enabledExtensionCount = extensionCount;
	info.ppEnabledExtensionNames = extensions;

	// turn on vulkan error checking
	const char* layers[] = { "VK_LAYER_KHRONOS_validation" };
	info.enabledLayerCount = 1;
	info.ppEnabledLayerNames = layers;

	// create the instance: the connection between the app and vulkan
	VkInstance instance = VK_NULL_HANDLE;
	VkResult result = vkCreateInstance(&info, nullptr, &instance);

	if (result != VK_SUCCESS)
	{
		cerr << "vkCreate instance failed, code: " << result << endl;
		return 1;
	}

	cout << "vulkan instance created" << endl;

	// ask how many gpus we have 
	uint32_t deviceCount = 0;
	vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
	vector<VkPhysicalDevice> devices(deviceCount);
	vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

	for (VkPhysicalDevice gpu : devices)
	{
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(gpu, &props);
		cout << "GPU: " << props.deviceName << endl;
	}

	// Pick the NVIDIA gpu 
	VkPhysicalDevice gpu = VK_NULL_HANDLE;
	for (VkPhysicalDevice candidate : devices)
	{
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(candidate, &props);
		bool isDescrete = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
		bool isWrapper = string(props.deviceName).find("Microsoft") == 0;
		if (isDescrete && !isWrapper)
		{
			gpu = candidate;
			cout << "Using device: " << props.deviceName << "\n" << endl;
			break;
		}
	}
	if (gpu == VK_NULL_HANDLE)
	{
		cerr << "No descrete GPU found!" << endl;
		return 1;
	}

	// find the queue family 0 I belive to draw and show images in the window
	uint32_t familyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, nullptr);
	vector<VkQueueFamilyProperties> families(familyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, families.data());

	uint32_t queueFamily = UINT32_MAX;
	for (uint32_t i = 0; i < familyCount; i++)
	{
		bool canDraw = (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;
		bool canShow = SDL_Vulkan_GetPresentationSupport(instance, gpu, i);
		if (canDraw && canShow)
		{
			queueFamily = i;
			cout << "Queue Family: " << i << endl;
			break;
		}
	}
	if (queueFamily == UINT32_MAX)
	{
		cout << "no queue family can draw or show" << endl;
		return 1;
	}
	// ask for 1 queue from that family
	float priority = 1.0f;
	VkDeviceQueueCreateInfo queueInfo{
		.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
		.queueFamilyIndex = queueFamily,
		.queueCount = 1,
		.pQueuePriorities = &priority
	};

	// turn on vulkan 1.3 features
	VkPhysicalDeviceVulkan13Features features13{
		.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
		.synchronization2 = true,
		.dynamicRendering = true,
	};

	// swapchain lets the gpu show images in a window
	const char* deviceExtension[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };

	// create the device
	VkDeviceCreateInfo deviceInfo{
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.pNext = &features13,
		.queueCreateInfoCount = 1,
		.pQueueCreateInfos = &queueInfo,
		.enabledExtensionCount = 1,
		.ppEnabledExtensionNames = deviceExtension
	};

	VkDevice device = VK_NULL_HANDLE;
	if (vkCreateDevice(gpu, &deviceInfo, nullptr, &device) != VK_SUCCESS)
	{
		cerr << "vkCreate Device failed :( " << endl;
		return 1;
	}

	VkQueue queue = VK_NULL_HANDLE;
	vkGetDeviceQueue(device, queueFamily, 0, &queue);
	cout << "Device created, queue Family: " << queueFamily << "\n" << endl;
	//chk(vkCreateDevice(devices[deviceIndex], &deviceCI, nullptr, &device));

	// connect the SDL window to vulkan 
	VkSurfaceKHR surface = VK_NULL_HANDLE;
	if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface))
	{
		cerr << "Surface failed: " << SDL_GetError() << endl;
		return 1;
	}
	cout << "surface created! \n" << endl;

	// 6. SWAP CHAIN
	VkSurfaceCapabilitiesKHR caps{};
	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps);
	VkSwapchainCreateInfoKHR swapInfo{
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.surface = surface,
		.minImageCount = caps.minImageCount,
		.imageFormat = VK_FORMAT_B8G8R8A8_SRGB,
		.imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
		.imageExtent = caps.currentExtent,
		.imageArrayLayers = 1,
		.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
		.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
		.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		.presentMode = VK_PRESENT_MODE_FIFO_KHR
	};

	// create the swap chain
	VkSwapchainKHR swapchain = VK_NULL_HANDLE;
	if (vkCreateSwapchainKHR(device, &swapInfo, nullptr, &swapchain) != VK_SUCCESS)
	{
		cerr << "vkCreateSwapChainKHR failed" << endl;
		return 1;
	}

	// get the images the swaphcian made
	uint32_t imageCount = 0;
	vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
	vector<VkImage> images(imageCount);
	vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images.data());

	// make a view for each image
	vector<VkImageView> imageViews(imageCount);
	for (uint32_t i = 0; i < imageCount; i++)
	{
		VkImageViewCreateInfo viewInfo{
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = images[i],
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = VK_FORMAT_B8G8R8A8_SRGB,
			.subresourceRange{ .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1 }
		};

		vkCreateImageView(device, &viewInfo, nullptr, &imageViews[i]);
	}

	cout << "Swap chain created with: " << imageCount << " images, "
		<< caps.currentExtent.width << "x " << caps.currentExtent.height << "y \n" << endl;
	// end of part 6 

	// part7 clear the window to one color, command pool 
	// we have to record this into command buffers and then submit them to a queue
	VkCommandPoolCreateInfo poolInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
		.queueFamilyIndex = queueFamily
	};
	VkCommandPool commandPool = VK_NULL_HANDLE;
	vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool);

	// command buffer will be recorded on the CPU and excecuted on the GPU
	VkCommandBufferAllocateInfo cmdAllocateInfo
	{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = commandPool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = 1
	};
	VkCommandBuffer cmd = VK_NULL_HANDLE;
	vkAllocateCommandBuffers(device, &cmdAllocateInfo, &cmd);

	// 
	VkFenceCreateInfo fenceInfo
	{
		.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
		.flags = VK_FENCE_CREATE_SIGNALED_BIT
	};

	VkFence frameDone = VK_NULL_HANDLE;
	vkCreateFence(device, &fenceInfo, nullptr, &frameDone);

	// semaphores lets GPUs steps wait for each other
	VkSemaphoreCreateInfo semInfo
	{
		  .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
	};

	VkSemaphore imageReady = VK_NULL_HANDLE;
	vkCreateSemaphore(device, &semInfo, nullptr, &imageReady);
	vector<VkSemaphore> renderDone(imageCount);
	for (VkSemaphore& s : renderDone)
	{
		vkCreateSemaphore(device, &semInfo, nullptr, &s);
	}

	/*
		*****************************************
		* Vertex and shaders
		* ***************************************
	*/


	// compile one GLSL file into a .spv next to apptwo.exe, using glslc from the Vulkan SDK
	auto compileShader = [](const string& source, const string& output) -> bool
	{
		string glslc = string(SDL_getenv("VULKAN_SDK")) + "\\Bin\\glslc.exe";
		const char* args[] = { glslc.c_str(), "--target-env=vulkan1.3",
		source.c_str(), "-o", output.c_str(), nullptr };
		SDL_Process* process = SDL_CreateProcess(args, false);
		if (!process)
		{
			cerr << "Could not run glslc: " << SDL_GetError() << endl;
			return false;
		}
		int exitCode = -1;
		SDL_WaitProcess(process, true, &exitCode);
		SDL_DestroyProcess(process);
		return exitCode == 0;
	};

	// shader sources live next to apptwo.cpp, the .spv files go next to apptwo.exe
	//
	//string shaderDir = SHADER_DIR;
	//string exeDir = SDL_GetBasePath();
	//if (!compileShader(shaderDir + "/shader.vert", exeDir + "vert.spv") ||
	//	!compileShader(shaderDir + "/shader.frag", exeDir + "frag.spv"))
	//{
	//	cerr << "Shader compile failed, see the glslc errors above" << endl;
	//	return 1;
	//}
	//cout << "Shaders compiled" << endl;

	// shader source live next to apptwo.cpp
	string shaderDir = SHADER_DIR;
	string exeDir = SDL_GetBasePath();
	string vertPath = shaderDir + "/shader.vert";
	string fragPath = shaderDir + "/shader.frag";

	// read .spv file 
	auto loadShader = [&](const char* name) -> VkShaderModule
	{
		string path = string(SDL_GetBasePath()) + name;
		ifstream file(path, ios::binary | ios::ate);
		if (!file)
		{
			cerr << "Could not open " << path << endl;
			return VK_NULL_HANDLE;
		}
		size_t size = (size_t)file.tellg();
		vector<uint32_t> code(size / 4);
		file.seekg(0);
		file.read((char*)code.data(), size);

		VkShaderModuleCreateInfo moduleInfo
		{
				.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
				.codeSize = size,
				.pCode = code.data()
		};
		VkShaderModule module = VK_NULL_HANDLE;
		vkCreateShaderModule(device, &moduleInfo, nullptr, &module);
		return module;
	};

	// no vertex buffer: the vertex shader makes positions from gl_VertexIndex
	VkPipelineVertexInputStateCreateInfo vertexInput
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
	};

	// every 3 vertices make one triangle
	VkPipelineInputAssemblyStateCreateInfo inputAssembly
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
			.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST
	};

	// 1 viewport and 1 scissor, their sizes are set each frame
	VkPipelineViewportStateCreateInfo viewportState
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
			.viewportCount = 1,
			.scissorCount = 1
	};

	// fill the triangle, and draw it whichever way it faces
	VkPipelineRasterizationStateCreateInfo raster
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
			.polygonMode = VK_POLYGON_MODE_FILL,
			.cullMode = VK_CULL_MODE_NONE,
			.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
			.lineWidth = 1.0f
	};

	// 1 sample per pixel, no anti-aliasing
	VkPipelineMultisampleStateCreateInfo multisample
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
			.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT
	};

	// no blending: the shader's color replaces the pixel, all 4 channels written
	VkPipelineColorBlendAttachmentState blendAttachment
	{
			.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
							VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
	};
	VkPipelineColorBlendStateCreateInfo blend
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
			.attachmentCount = 1,
			.pAttachments = &blendAttachment
	};

	// viewport and scissor are set while drawing, not baked into the pipeline
	VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamicState
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
			.dynamicStateCount = 2,
			.pDynamicStates = dynamicStates
	};

	// dynamic rendering: tell the pipeline the format of the image it draws into
	VkFormat colorFormat = VK_FORMAT_B8G8R8A8_SRGB;
	VkPipelineRenderingCreateInfo renderingInfo
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
			.colorAttachmentCount = 1,
			.pColorAttachmentFormats = &colorFormat
	};

	// pipeline layout: lists the data the shaders read (empty for now)
	VkPipelineLayoutCreateInfo layoutInfo
	{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO
	};
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	vkCreatePipelineLayout(device, &layoutInfo, nullptr, &pipelineLayout);

	// build the pipeline from the shader files: compile, load, create
    // returns VK_NULL_HANDLE if anything fails, so a shader typo never crashes the app
	auto buildPipeline = [&]() -> VkPipeline
	{
		if (!compileShader(vertPath, exeDir + "vert.spv") ||
			!compileShader(fragPath, exeDir + "frag.spv"))
		{
			cerr << "Shader compile failed, see the glslc errors above" << endl;
			return VK_NULL_HANDLE;
		}

		VkShaderModule vertModule = loadShader("vert.spv");
		VkShaderModule fragModule = loadShader("frag.spv");
		if (!vertModule || !fragModule) return VK_NULL_HANDLE;

		// the two shader stages and the function each one starts in
		VkPipelineShaderStageCreateInfo stages[2]
		{
			{
				.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
				.stage = VK_SHADER_STAGE_VERTEX_BIT,
				.module = vertModule,
				.pName = "main"
			},
			{
				.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
				.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
				.module = fragModule,
				.pName = "main"
			}
		};

		// put it all together into one pipeline
		VkGraphicsPipelineCreateInfo pipelineInfo
		{
			.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
			.pNext = &renderingInfo,
			.stageCount = 2,
			.pStages = stages,
			.pVertexInputState = &vertexInput,
			.pInputAssemblyState = &inputAssembly,
			.pViewportState = &viewportState,
			.pRasterizationState = &raster,
			.pMultisampleState = &multisample,
			.pColorBlendState = &blend,
			.pDynamicState = &dynamicState,
			.layout = pipelineLayout
		};
		VkPipeline newPipeline = VK_NULL_HANDLE;
		VkResult created = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &newPipeline);

		// the pipeline keeps its own copy, so the modules can go now
		vkDestroyShaderModule(device, vertModule, nullptr);
		vkDestroyShaderModule(device, fragModule, nullptr);

		if (created != VK_SUCCESS)
		{
			cerr << "vkCreateGraphicsPipelines failed" << endl;
			return VK_NULL_HANDLE;
		}
		return newPipeline;
	};

	VkPipeline pipeline = buildPipeline();
	if (pipeline == VK_NULL_HANDLE) return 1;
	cout << "Pipeline created" << endl;

	// remember when the shader files were last saved
	auto lastVertWrite = filesystem::last_write_time(vertPath);
	auto lastFragWrite = filesystem::last_write_time(fragPath);



	/*
		*****************************************
		* Window stuff
		* ***************************************
	*/
	// keep the window open until is closed
	bool running = true;
	while (running)
	{
		// handle window events without stopping
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT) running = false;
		}

		// hot reload: if a shader file was saved, rebuild the pipeline
		error_code vertError, fragError;
		auto vertWrite = filesystem::last_write_time(vertPath, vertError);
		auto fragWrite = filesystem::last_write_time(fragPath, fragError);
		if (!vertError && !fragError && (vertWrite != lastVertWrite || fragWrite != lastFragWrite))
		{
			lastVertWrite = vertWrite;
			lastFragWrite = fragWrite;

			// the GPU may still be drawing with the old pipeline, so wait for it first
			vkDeviceWaitIdle(device);
			VkPipeline newPipeline = buildPipeline();
			if (newPipeline != VK_NULL_HANDLE)
			{
				vkDestroyPipeline(device, pipeline, nullptr);
				pipeline = newPipeline;
				cout << "Shaders reloaded" << endl;
			}
		}

		// Wait until the GPU finishes the last frame 
		vkWaitForFences(device, 1, &frameDone, VK_TRUE, UINT64_MAX);

		// Get the next swap chain image
		uint32_t imageIndex = 0;
		VkResult acquired = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX,
			imageReady, VK_NULL_HANDLE, &imageIndex);

		if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR)
		{
			cerr << "aquired failed: " << acquired << endl;
			continue;
		}
			

		vkResetFences(device, 1, &frameDone);

		// start recording commands
		vkResetCommandBuffer(cmd, 0);
		VkCommandBufferBeginInfo beginInfo
		{
			.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
			.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
		};
		vkBeginCommandBuffer(cmd, &beginInfo);

		// get the image ready to be drawn into
		VkImageMemoryBarrier2 toDraw
		{
			.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
			.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_2_NONE,
			.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
			.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
			.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.image = images[imageIndex],
			.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 }
		};

		VkDependencyInfo drawDep
		{
			.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
			.imageMemoryBarrierCount = 1,
			.pImageMemoryBarriers = &toDraw
		};
		vkCmdPipelineBarrier2(cmd, &drawDep);

		// clear the image to one color
		VkRenderingAttachmentInfo colorAttachmentInfo
		{
			.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
			.imageView = imageViews[imageIndex],
			.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
			.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
			.clearValue{ .color{ 0.0f, 0.0f, 0.2f, 1.0f } }
		};

		VkRenderingInfo renderInfo
		{
			.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
			.renderArea{ .extent{ caps.currentExtent } },
			.layerCount = 1,
			.colorAttachmentCount = 1,
			.pColorAttachments = &colorAttachmentInfo,
			//.pDepthAttachment = &depthAttachmentInfo
		};
		vkCmdBeginRendering(cmd, &renderInfo);

		// use our pipiline for the next drawn
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

		// draw over the whole window 
		VkViewport viewport
		{
			.width = (float)caps.currentExtent.width,
			.height = (float)caps.currentExtent.height,
			.maxDepth = 1.0f
		};
		VkRect2D scissor{ .extent = caps.currentExtent };
		vkCmdSetViewport(cmd, 0, 1, &viewport);
		vkCmdSetScissor(cmd, 0, 1, &scissor);

		// the one bi triangle from the vertex shader
		vkCmdDraw(cmd, 3, 1, 0, 0);

		vkCmdEndRendering(cmd);

		// get the image Ready to be shown on the screen
		VkImageMemoryBarrier2 toShown
		{
			 .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
			.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_2_NONE,
			.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
			.image = images[imageIndex],
			.subresourceRange = {  VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 }
		};
		VkDependencyInfo showDep
		{
			.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
			.imageMemoryBarrierCount = 1,
			.pImageMemoryBarriers = &toShown
		};
		vkCmdPipelineBarrier2(cmd, &showDep);
		vkEndCommandBuffer(cmd);

		// send the cocmmands to the gpu 
		VkSemaphoreSubmitInfo waitInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
			.semaphore = imageReady,
			.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
		};
		VkSemaphoreSubmitInfo signalInfo
		{
			.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
			.semaphore = renderDone[imageIndex],
			.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
		};
		VkCommandBufferSubmitInfo cmdInfo
		{
			.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
			.commandBuffer = cmd
		};
		VkSubmitInfo2 submit
		{
			.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
			.waitSemaphoreInfoCount = 1,
			.pWaitSemaphoreInfos = &waitInfo,
			.commandBufferInfoCount = 1,
			.pCommandBufferInfos = &cmdInfo,
			.signalSemaphoreInfoCount = 1,
			.pSignalSemaphoreInfos = &signalInfo,
		};
		vkQueueSubmit2(queue, 1, &submit, frameDone);

		// show the image on screen final step
		VkPresentInfoKHR present
		{
			.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
			.waitSemaphoreCount = 1,
			.pWaitSemaphores = &renderDone[imageIndex],
			.swapchainCount = 1,
			.pSwapchains = &swapchain,
			.pImageIndices = &imageIndex
		};
		vkQueuePresentKHR(queue, &present);

		// end of while loop
	}

	/*
		*****************************************
		* Clean up and destroy
		* ***************************************
	*/
	// wait for the gpu to finish before cleaning up 
	vkDeviceWaitIdle(device);
	
	// clean up pipiline
	vkDestroyPipeline(device, pipeline, nullptr);
	vkDestroyPipelineLayout(device, pipelineLayout, nullptr);

	// clean up destroy
	for (VkSemaphore s : renderDone)
		vkDestroySemaphore(device, s, nullptr);
	vkDestroySemaphore(device, imageReady, nullptr);
	vkDestroyFence(device, frameDone, nullptr);
	vkDestroyCommandPool(device, commandPool, nullptr);

	for (VkImageView view : imageViews)
		vkDestroyImageView(device, view, nullptr);
	vkDestroySwapchainKHR(device, swapchain, nullptr);
	vkDestroyDevice(device, nullptr);

	// things made from the instance instance surfce first, instance last
	SDL_Vulkan_DestroySurface(instance, surface, nullptr);
	vkDestroyInstance(instance, nullptr);

	SDL_DestroyWindow(window);
	SDL_Quit();

	return 0;
}
