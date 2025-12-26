#pragma once

#include "GaiaRenderer.h"

namespace Gaia
{
	class Texture
	{
	private:
		static std::unordered_map<uint64_t, std::shared_ptr<Texture>> globalTextureResource; //need to shift to a resource manager
	public:
		Texture() = default;
		~Texture()
		{
			if (pixelData != nullptr)
				delete pixelData;
			if (pixelData16 != nullptr)
				delete pixelData16;
		}
		static std::unordered_map<uint64_t, std::shared_ptr<Texture>>& GetGlobalTextureResource() { return globalTextureResource; }
		static std::shared_ptr<Texture>& Create(const char* path, bool use16Bit=false);
		//static std::shared_ptr<Texture> Create(int width, int height, int channels, char* data);

		inline int GetWidth() { return width; }
		inline int GetHeight() { return height; }
		inline int GetNumChannels() { return numChannels; }
		void UploadToGPU(IContext& context, ICommandBuffer& cmdBuff);
		void convertToRGBA(int originalChannel);
		TextureHandle GetGpuHandle()
		{
			GAIA_ASSERT(((TextureHandle)textureHandle).isValid(),"Gpu Texture Handle not created");
			return textureHandle; 
		}
		//void 
	private:
		void load16bit(const char* path);
		void load(const char* path);
		void loadDefaultWhite();
	private:
		int width = 0;
		int height = 0;
		int numChannels = 0;
		bool is16bit = false;
		unsigned char* pixelData = nullptr;
		unsigned short* pixelData16 = nullptr;
		Holder<TextureHandle> textureHandle;
		
	};

}