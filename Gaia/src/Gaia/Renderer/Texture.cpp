#include "pch.h"
#include "stb_image.cpp"
#include "Texture.h"
#include "Gaia/UUID.h"

namespace Gaia
{
	std::unordered_map<uint64_t, std::shared_ptr<Texture>> Texture::globalTextureResource;
	std::shared_ptr<Texture>& Gaia::Texture::Create(const char* path, bool use16Bit)
	{
		uint64_t uuid = UUID(std::string(path));
		GAIA_CORE_INFO("{} uuid is {}", path, uuid);
		if (globalTextureResource.find(uuid) == globalTextureResource.end())
		{
			std::shared_ptr<Texture> texture = std::make_shared<Texture>();
			texture->is16bit = use16Bit;
			if (use16Bit)
				texture->load16bit(path);
			else
				texture->load(path);
			
			return globalTextureResource[uuid] = texture;
		}
		else
			return globalTextureResource[uuid];
	}

	void Texture::UploadToGPU(IContext& context, ICommandBuffer& cmdBuff)
	{
		if (((TextureHandle)textureHandle).isValid())
			return;
		Format format = Format_Invalid;
		switch (numChannels)
		{
		case 1:
			if (is16bit)
				format = Format_R_UN16;
			else
				format = Format_R_UN8;
			break;
		case 2:
			if (is16bit)
				format = Format_RG_UN16;
			else
				format = Format_RG_UN8;
			break;
		case 3:
			if (is16bit)
				format = Format_RGBA_UN16;
			else
				format = Format_RGBA_UN8;
			convertToRGBA(3);
			break;
		case 4:
			if (is16bit)
				format = Format_RGBA_UN16;
			else
				format = Format_RGBA_UN8;
			break;
		default:
			format = Format_RGBA_UN8;
		}
		TextureDesc desc
		{
			.type = TextureType_2D,
			.format = format,
			.dimensions = {(uint32_t)width,(uint32_t)height,1},
			.numLayers = 1,
			.numSamples = 1,
			.usage = TextureUsageBits_Sampled,
			.numMipLevels = 1,
			.storage = StorageType_Device,
		};
		textureHandle = context.createTexture(desc);
		size_t numBytes = is16bit ? sizeof(unsigned short) : sizeof(unsigned char);
		BufferDesc stagingBufferDesc{
			.usage_type = BufferUsageBits_Storage,
			.storage_type = StorageType_HostVisible,
			.size = width*height*numChannels * numBytes,
		};

		auto stagingBuffer = context.createBuffer(stagingBufferDesc);
		if (is16bit)
		{
			cmdBuff.copyBuffer(stagingBuffer, pixelData16, stagingBufferDesc.size);
			stbi_image_free(pixelData16);
			pixelData16 = nullptr;
		}
		else
		{
			cmdBuff.copyBuffer(stagingBuffer, pixelData, stagingBufferDesc.size);
			stbi_image_free(pixelData);
			pixelData = nullptr;
		}

		cmdBuff.cmdTransitionImageLayoutTransferQueue(textureHandle, ImageLayout_TRANSFER_DST_OPTIMAL);
		cmdBuff.cmdCopyBufferToImage(stagingBuffer, textureHandle);
		cmdBuff.cmdTransitionImageLayoutTransferQueue(textureHandle, ImageLayout_SHADER_READ_ONLY_OPTIMAL);

	}

	void Texture::convertToRGBA(int originalChannel)
	{
		if (is16bit)
		{
			int rgbSize = width * height * originalChannel;
			int rgbaSize = width * height * 4;

			unsigned short* rgbaData = new unsigned short[rgbaSize];

			for (int i = 0, j = 0; i < rgbSize; i += 3, j += 4) {
				rgbaData[j] = pixelData16[i];     // R
				rgbaData[j + 1] = pixelData16[i + 1]; // G
				rgbaData[j + 2] = pixelData16[i + 2]; // B
				rgbaData[j + 3] = (1<<16)-1;          // A (default 255 = fully opaque)
			}
			delete[] pixelData16;
			pixelData16 = std::move(rgbaData);
		}
		else
		{
			int rgbSize = width * height * originalChannel;
			int rgbaSize = width * height * 4;

			unsigned char* rgbaData = new unsigned char[rgbaSize];
			int j = 0;
			for (int i = 0 ; i < rgbSize; i+=3) {
				rgbaData[j] = pixelData[i];     // R
				rgbaData[j + 1] = pixelData[i + 1]; // G
				rgbaData[j + 2] = pixelData[i + 2]; // B
				rgbaData[j + 3] = (1 << 8) - 1;          // A (default 255 = fully opaque) 
				j += 4;
			}
			delete[] pixelData;
			pixelData = std::move(rgbaData);
		}
		numChannels = 4;
	}

	void Texture::load16bit(const char* path)
	{
		stbi_set_flip_vertically_on_load(1);
		pixelData16 = stbi_load_16(path, &width, &height, &numChannels, 0);

		if (pixelData16 == nullptr)
		{
			GAIA_CORE_ERROR("no 16bit image found on the specified path!! loading default white");
			loadDefaultWhite();
		}
	}
	void Texture::load(const char* path)
	{
		stbi_set_flip_vertically_on_load(1);
		pixelData = stbi_load(path, &width, &height, &numChannels, 0);
		if (stbi_failure_reason())
			GAIA_CORE_ERROR("STB IMAGE LOADING FAILED REASON :- {}",stbi_failure_reason());
		if (pixelData == nullptr)
		{
			GAIA_CORE_ERROR("no image found on the specified path!! loading default white");
			loadDefaultWhite();
		}
	}
	void Texture::loadDefaultWhite()
	{
		if (is16bit)
		{
			pixelData16 = new unsigned short[4];
			pixelData16[0] = (1<<16)-1;
			pixelData16[1] = (1<<16)-1;
			pixelData16[2] = (1<<16)-1;
			pixelData16[3] = (1<<16)-1;
		}
		else {

			pixelData = new unsigned char[4];
			pixelData[0] = (1<<8)-1;
			pixelData[1] = (1<<8)-1;
			pixelData[2] = (1<<8)-1;
			pixelData[3] = (1<<8)-1;
		}

		width = 1;
		height = 1;
		numChannels = 4;
	}
}