#include "dx11.h"

#include <DirectXTex.h>

#include "GLTFLoader.h"
#include "Mesh/AnimationRetarget.h"

#include "Lib/logging.h"



static inline int32 _log2(float x)
{
	uint32 ix = (uint32&)x;
	uint32 exp = (ix >> 23) & 0xFF;
	int32 log2 = int32(exp) - 127;

	return log2;
}


static void EnsureCacheDirectoryExists(LPCWSTR directoryPath) {
	char cachePathA[MAX_PATH];
	WideCharToMultiByte(CP_ACP, 0, directoryPath, -1, cachePathA, MAX_PATH, NULL, NULL);

	struct stat st = { 0 };
	if (stat(cachePathA, &st) == -1) {
		_mkdir(cachePathA);
		Log("Created cache directory\n");
	}
}

static bool GetFileModificationTime(const char* filePath, time_t& modTime) {
	struct stat st;
	if (stat(filePath, &st) == 0) {
		modTime = st.st_mtime;
		return true;
	}
	return false;
}

// wide version
static bool GetFileModificationTimeW(LPCWSTR filePath, time_t& modTime) {
	struct _stat st;
	char filePathA[MAX_PATH];
	WideCharToMultiByte(CP_ACP, 0, filePath, -1, filePathA, MAX_PATH, NULL, NULL);

	if (_stat(filePathA, &st) == 0) {
		modTime = st.st_mtime;
		return true;
	}
	return false;
}

//////////////////////////////////////////////////////////////////////////////////

ID3D11Device* device = NULL;
ID3D11DeviceContext* context = NULL;
IDXGISwapChain* swapChain = NULL;

//////////////////////////////////////////////////////////////////////////////////

ID3D11RasterizerState* Rasterizer::rasterState[4];

void Rasterizer::Cull(cullmode mode)
{
	context->RSSetState(rasterState[(int)mode]);
}

void Rasterizer::Scissors(rect r)
{
	D3D11_RECT rect = { r.x,r.y,r.z,r.w };
	context->RSSetScissorRects(1, &rect);
}

void Rasterizer::Init(int width, int height)
{
	D3D11_RASTERIZER_DESC rasterizerState;
	rasterizerState.FillMode = D3D11_FILL_SOLID;
	rasterizerState.CullMode = D3D11_CULL_NONE;
	rasterizerState.FrontCounterClockwise = true;
	rasterizerState.DepthBias = false;
	rasterizerState.DepthBiasClamp = 0;
	rasterizerState.SlopeScaledDepthBias = 0;
	rasterizerState.DepthClipEnable = false;
	rasterizerState.ScissorEnable = true;
	rasterizerState.MultisampleEnable = false;
	rasterizerState.AntialiasedLineEnable = true;
	device->CreateRasterizerState(&rasterizerState, &rasterState[0]);

	rasterizerState.CullMode = D3D11_CULL_FRONT;
	device->CreateRasterizerState(&rasterizerState, &rasterState[1]);

	rasterizerState.CullMode = D3D11_CULL_BACK;
	device->CreateRasterizerState(&rasterizerState, &rasterState[2]);

	rasterizerState.CullMode = D3D11_CULL_NONE;
	rasterizerState.FillMode = D3D11_FILL_WIREFRAME;
	device->CreateRasterizerState(&rasterizerState, &rasterState[3]);

	context->RSSetState(rasterState[0]);
	Rasterizer::Scissors(rect{ 0, 0, width, height });
}

//////////////////////////////////////////////////////////////////////////////////

DXGI_FORMAT Textures::dxTFormat[12] = {
	DXGI_FORMAT_R8G8B8A8_UNORM,     // u8
	DXGI_FORMAT_R8G8B8A8_SNORM,     // s8
	DXGI_FORMAT_R16G16B16A16_FLOAT, // s16
	DXGI_FORMAT_R32G32B32A32_FLOAT, // s32
	DXGI_FORMAT_R8_SNORM,           // r8

	DXGI_FORMAT_BC1_UNORM,          // bc1
	DXGI_FORMAT_BC2_UNORM,          // bc2
	DXGI_FORMAT_BC3_UNORM,          // bc3
	DXGI_FORMAT_BC4_UNORM,          // bc4
	DXGI_FORMAT_BC5_UNORM,          // bc5
	DXGI_FORMAT_BC6H_UF16,          // bc6h
	DXGI_FORMAT_BC7_UNORM           // bc7
};

D3D11_TEXTURE2D_DESC Textures::tdesc;
D3D11_SHADER_RESOURCE_VIEW_DESC Textures::svDesc;
D3D11_RENDER_TARGET_VIEW_DESC Textures::renderTargetViewDesc;
D3D11_DEPTH_STENCIL_VIEW_DESC Textures::descDSV;

ID3D11RenderTargetView* Textures::mrtView[8];

Textures::textureDesc Textures::Texture[max_tex];
std::unordered_map<std::string, int> Textures::TextureName;

int Textures::currentRT = 0;
int Textures::texturesCount = 0;

void Textures::CreateTex(int index, bool uav)
{
	auto cTex = Texture[index];

	tdesc.Width = (UINT)cTex.size.x;
	tdesc.Height = (UINT)cTex.size.y;
	tdesc.MipLevels = cTex.mipMaps ? (UINT)(_log2(max(cTex.size.x, cTex.size.y))) : 0;
	tdesc.ArraySize = 1;
	tdesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	tdesc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	tdesc.CPUAccessFlags = 0;
	tdesc.SampleDesc.Count = 1;
	tdesc.SampleDesc.Quality = 0;
	tdesc.Usage = D3D11_USAGE_DEFAULT;
	tdesc.Format = dxTFormat[cTex.format];

	if (uav)
	{
		tdesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		tdesc.MiscFlags = 0;
	}

	if (cTex.type == cube)
	{
		tdesc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE | tdesc.MiscFlags;
		tdesc.ArraySize = 6;
	}

	HRESULT hr = device->CreateTexture2D(&tdesc, NULL, &Texture[index].pTexture);

}

void Textures::ShaderRes(int index)
{
	svDesc.Format = tdesc.Format;
	svDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;

	if (Texture[index].type == cube)
	{
		svDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
		svDesc.TextureCube.MostDetailedMip = 0;
		svDesc.TextureCube.MipLevels = -1;

	}
	else
	{
		svDesc.Texture2D.MipLevels = -1;
		svDesc.Texture2D.MostDetailedMip = 0;
	}

	HRESULT hr = device->CreateShaderResourceView(Texture[index].pTexture, &svDesc, &Texture[index].TextureResView);
}

void Textures::rtView(int index)
{
	renderTargetViewDesc.Format = tdesc.Format;
	renderTargetViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	renderTargetViewDesc.Texture2D.MipSlice = 0;

	if (Texture[index].type == cube)
	{
		renderTargetViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
		renderTargetViewDesc.Texture2DArray.ArraySize = 1;
		renderTargetViewDesc.Texture2DArray.MipSlice = 0;

		for (int j = 0; j < 6; j++)
		{
			renderTargetViewDesc.Texture2DArray.FirstArraySlice = j;
			HRESULT hr = device->CreateRenderTargetView(Texture[index].pTexture, &renderTargetViewDesc, &Texture[index].RenderTargetView[0][j]);
		}
	}
	else
	{
		for (unsigned int m = 0; m < tdesc.MipLevels; m++)
		{
			renderTargetViewDesc.Texture2D.MipSlice = m;
			HRESULT hr = device->CreateRenderTargetView(Texture[index].pTexture, &renderTargetViewDesc, &Texture[index].RenderTargetView[m][0]);
		}
	}
}

void Textures::Depth(int index)
{
	auto cTex = Texture[index];

	tdesc.Width = (UINT)cTex.size.x;
	tdesc.Height = (UINT)cTex.size.y;
	tdesc.MipLevels = cTex.mipMaps ? (UINT)(_log2(max(cTex.size.x, cTex.size.y))) : 0;
	tdesc.CPUAccessFlags = 0;
	tdesc.SampleDesc.Count = 1;
	tdesc.SampleDesc.Quality = 0;
	tdesc.Usage = D3D11_USAGE_DEFAULT;

	tdesc.ArraySize = 1;
	tdesc.Format = DXGI_FORMAT_R32_TYPELESS;
	tdesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	tdesc.MiscFlags = 0;
	HRESULT hr = device->CreateTexture2D(&tdesc, NULL, &Texture[index].pDepth);

	descDSV.Format = DXGI_FORMAT_D32_FLOAT;
	descDSV.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	descDSV.Flags = 0;

	for (unsigned int m = 0; m < max(1, tdesc.MipLevels); m++)
	{
		descDSV.Texture2D.MipSlice = m;
		HRESULT hr = device->CreateDepthStencilView(Texture[index].pDepth, &descDSV, &Texture[index].DepthStencilView[m]);
	}
}

void Textures::shaderResDepth(int index)
{
	svDesc.Format = DXGI_FORMAT_R32_FLOAT;
	svDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	svDesc.Texture2D.MostDetailedMip = 0;
	svDesc.Texture2D.MipLevels = 1;

	HRESULT hr = device->CreateShaderResourceView(Texture[index].pDepth, &svDesc, &Texture[index].DepthResView);
}


int Textures::Create(std::string name, tType type, tFormat format, XMFLOAT2 size, bool mipMaps, bool depth, bool uav)
{
	if (texturesCount >= max_tex) {
		Log("Cannot create texture: limit (");
		Log(std::to_string(max_tex).c_str());
		Log(") has reached\n");
		return -1;
	}

	int curTex = texturesCount++;
	TextureName[name] = curTex;

	return ProcessCreating(curTex, type, format, size, mipMaps, depth, uav);
}

int Textures::Create(int index, tType type, tFormat format, XMFLOAT2 size, bool mipMaps, bool depth, bool uav)
{
	if (index >= max_tex - 1) {
		Log("Cannot create texture: the index exceeds the limit (");
		Log(std::to_string(max_tex).c_str());
		Log(")\n");
		return -1;
	}

	if (texturesCount >= max_tex) {
		Log("Cannot create texture: limit (");
		Log(std::to_string(max_tex).c_str());
		Log(") has reached\n");
		return -1;
	}

	texturesCount = max(index, texturesCount + 1);
	//std::string name = "texture_" + std::to_string(index);
	////std::string name = index == mainRTIndex ? "MainRT" : "texture_" + std::to_string(index);

	//TextureName[name] = index;

	return ProcessCreating(index, type, format, size, mipMaps, depth, uav);
}

int Textures::ProcessCreating(int index, tType type, tFormat format, XMFLOAT2 size, bool mipMaps, bool depth, bool uav)
{
	ZeroMemory(&tdesc, sizeof(tdesc));
	ZeroMemory(&svDesc, sizeof(svDesc));
	ZeroMemory(&renderTargetViewDesc, sizeof(renderTargetViewDesc));
	ZeroMemory(&descDSV, sizeof(descDSV));

	Texture[index].type = type;
	Texture[index].format = format;
	Texture[index].size = size;
	Texture[index].mipMaps = mipMaps;
	Texture[index].depth = depth;

	if (index != mainRTIndex)
	{
		Textures::CreateTex(index, uav);
		Textures::ShaderRes(index);

		if (!uav) {
			Textures::rtView(index);
		}
		else {
			D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc;
			ZeroMemory(&uavDesc, sizeof(uavDesc));
			uavDesc.Format = dxTFormat[format];
			uavDesc.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;
			uavDesc.Texture2D.MipSlice = 0;

			HRESULT hr = device->CreateUnorderedAccessView(Texture[index].pTexture, &uavDesc, &Texture[index].UnorderedAccessView);
		}
	}

	if (depth)
	{
		Textures::Depth(index);
		Textures::shaderResDepth(index);
	}

	return index;
}


void Textures::ReleaseTexture(int index)
{
	if (index != mainRTIndex && Texture[index].pTexture)
	{
		Texture[index].pTexture->Release();
		Texture[index].pTexture = nullptr;
	}
	if (Texture[index].TextureResView) { Texture[index].TextureResView->Release(); Texture[index].TextureResView = nullptr; }
	if (Texture[index].UnorderedAccessView) { Texture[index].UnorderedAccessView->Release(); Texture[index].UnorderedAccessView = nullptr; }
	if (Texture[index].pDepth) { Texture[index].pDepth->Release(); Texture[index].pDepth = nullptr; }
	if (Texture[index].DepthResView) { Texture[index].DepthResView->Release(); Texture[index].DepthResView = nullptr; }

	constexpr int maxMips = sizeof(Texture[index].DepthStencilView) / sizeof(Texture[index].DepthStencilView[0]);
	for (int m = 0; m < maxMips; m++)
	{
		if (Texture[index].DepthStencilView[m]) { Texture[index].DepthStencilView[m]->Release(); Texture[index].DepthStencilView[m] = nullptr; }
		for (int j = 0; j < 6; j++)
		{
			if (Texture[index].RenderTargetView[m][j]) { Texture[index].RenderTargetView[m][j]->Release(); Texture[index].RenderTargetView[m][j] = nullptr; }
		}
	}
}


void Textures::UnbindAll()
{
	ID3D11ShaderResourceView* const null[128] = { NULL };
	context->VSSetShaderResources(0, 128, null);
	context->PSSetShaderResources(0, 128, null);
}

void Textures::SetViewport(int index, byte level = 0)
{
	XMFLOAT2 size = Textures::Texture[index].size;
	float denom = powf(2, level);

	D3D11_VIEWPORT vp;

	vp.Width = (FLOAT)size.x / denom;
	vp.Height = (FLOAT)size.y / denom;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	vp.TopLeftX = 0;
	vp.TopLeftY = 0;

	context->RSSetViewports(1, &vp);

	rect r = rect{ 0,0,(int)vp.Width ,(int)vp.Height };
	Rasterizer::Scissors(r);
}

void Textures::CopyColor(int source, int destination)
{
	context->CopyResource(Texture[destination].pTexture, Texture[source].pTexture);
}

void Textures::CopyDepth(int source, int destination)
{
	context->CopyResource(Texture[destination].pDepth, Texture[source].pDepth);
}


void Textures::TextureToShader(std::string texName, unsigned int slot, targetshader tA)
{
	if (texName.empty()) return;

	auto it = TextureName.find(texName);
	if (it != TextureName.end())
	{
		TextureToShader(it->second, slot, tA);
	}
}

void Textures::TextureToShader(int texIndex, unsigned int slot, targetshader tA)
{
	if (tA == targetshader::both || tA == targetshader::vertex)
	{
		context->VSSetShaderResources(slot, 1, &Texture[texIndex].TextureResView);
	}

	if (tA == targetshader::both || tA == targetshader::pixel)
	{
		context->PSSetShaderResources(slot, 1, &Texture[texIndex].TextureResView);
	}
}


void Textures::CreateMipMap(int texture)
{
	context->GenerateMips(Texture[texture].TextureResView);
}


void Textures::RenderTarget(std::string target, unsigned int level)
{
	if (target.empty()) return;

	auto it = TextureName.find(target);
	if (it != TextureName.end())
	{
		RenderTarget(it->second, level);
	}
}

void Textures::RenderTarget(int target, unsigned int level)
{
	currentRT = target;

	auto depthStencil = Texture[target].depth ? Texture[target].DepthStencilView[0] : 0;

	if (Texture[target].type == tType::flat)
	{
		context->OMSetRenderTargets(1, &Texture[target].RenderTargetView[0][0], depthStencil);
	}

	if (Texture[target].type == tType::cube)
	{
		context->OMSetRenderTargets(6, &Texture[target].RenderTargetView[0][0], 0);
	}

	SetViewport(target, level);
}


void Textures::DepthTarget(std::string depthTarget, int depthMipLevel = 0)
{
	if (depthTarget.empty()) return;

	auto it = TextureName.find(depthTarget);
	if (it != TextureName.end())
	{
		DepthTarget(it->second, depthMipLevel);
	}
}

void Textures::DepthTarget(int depthTarget, int depthMipLevel = 0)
{
	auto depthStencil = Texture[depthTarget].depth ? Texture[depthTarget].DepthStencilView[depthMipLevel] : 0;
	context->OMSetRenderTargets(1, &Texture[currentRT].RenderTargetView[depthMipLevel][0], depthStencil);

	SetViewport(currentRT, 0);
}


void Textures::LoadTGATexture(const std::string name, const char* filename)
{
	int error, bpp, imageSize, index, i, j, k;
	FILE* filePtr;
	unsigned int count;
	TargaHeader targaFileHeader;
	unsigned char* targaImage;
	unsigned char* targaData;
	unsigned int rowPitch;

	// Open the targa file for reading in binary.
	error = fopen_s(&filePtr, filename, "rb");
	if (error != 0)
	{
		return;
	}

	// Read in the file header.
	count = (unsigned int)fread(&targaFileHeader, sizeof(TargaHeader), 1, filePtr);
	if (count != 1)
	{
		return;
	}

	// Get the important information from the header.
	int m_height = (int)targaFileHeader.height;
	int m_width = (int)targaFileHeader.width;
	bpp = (int)targaFileHeader.bpp;

	// Check that it is 32 bit and not 24 bit.
	if (bpp != 32)
	{
		return;
	}

	// Calculate the size of the 32 bit image data.
	imageSize = m_width * m_height * 4;

	// Allocate memory for the targa image data.
	targaImage = new unsigned char[imageSize];

	// Read in the targa image data.
	count = (unsigned int)fread(targaImage, 1, imageSize, filePtr);
	if (count != imageSize)
	{
		return;
	}

	// Close the file.
	error = fclose(filePtr);
	if (error != 0)
	{
		return;
	}

	// Allocate memory for the targa destination data.
	targaData = new unsigned char[imageSize];

	// Initialize the index into the targa destination data array.
	index = 0;

	// Initialize the index into the targa image data.
	k = (m_width * m_height * 4) - (m_width * 4);

	// Now copy the targa image data into the targa destination array in the correct order since the targa format is stored upside down and also is not in RGBA order.
	for (j = 0; j < m_height; j++)
	{
		for (i = 0; i < m_width; i++)
		{
			targaData[index + 0] = targaImage[k + 2];  // Red.
			targaData[index + 1] = targaImage[k + 1];  // Green.
			targaData[index + 2] = targaImage[k + 0];  // Blue
			targaData[index + 3] = targaImage[k + 3];  // Alpha

			// Increment the indexes into the targa data.
			k += 4;
			index += 4;
		}

		// Set the targa image data index back to the preceding row at the beginning of the column since its reading it in upside down.
		k -= (m_width * 8);
	}

	const int texIndex = Create(name, tType::flat, tFormat::u8, XMFLOAT2(targaFileHeader.width, targaFileHeader.height), true, false);

	// Set the row pitch of the targa image data.
	rowPitch = (m_width * 4) * sizeof(unsigned char);

	// Copy the targa image data into the texture.
	context->UpdateSubresource(Texture[texIndex].pTexture, 0, NULL, targaData, rowPitch, 0);

	// Generate mipmaps for this texture.
	context->GenerateMips(Texture[texIndex].TextureResView);

	// Release the targa image data now that it was copied into the destination array.
	delete[] targaImage;
	targaImage = 0;

	// Release the targa image data now that the image data has been loaded into the texture.
	delete[] targaData;
	targaData = 0;
}

// TODO: Make this algorithm without decompression
void Textures::LoadDDSTexture(const std::string name, const wchar_t* filename)
{
	using namespace DirectX;

	// 1. Loading DDS file
	TexMetadata metadata;
	ScratchImage scratchImage;
	HRESULT hr = LoadFromDDSFile(filename, DDS_FLAGS_NONE, &metadata, scratchImage);

	if (FAILED(hr))
	{
		Log("Failed to load DDS file\n");
		return;
	}

	// 2. Checking the dimension
	if (metadata.dimension != TEX_DIMENSION_TEXTURE2D)
	{
		Log("DDS is not a 2D texture\n");
		return;
	}

	// 3. ALWAYS decompress/convert to R8G8B8A8_UNORM
	ScratchImage rgbaImage;

	if (DirectX::IsCompressed(metadata.format))
	{
		// Compressed format -> decompression
		hr = Decompress(scratchImage.GetImages(), scratchImage.GetImageCount(),
			metadata, DXGI_FORMAT_R8G8B8A8_UNORM, rgbaImage);
	}
	else
	{
		// Uncompressed, but not the right format -> conversion
		hr = Convert(scratchImage.GetImages(), scratchImage.GetImageCount(),
			metadata, DXGI_FORMAT_R8G8B8A8_UNORM,
			TEX_FILTER_DEFAULT, TEX_THRESHOLD_DEFAULT, rgbaImage);
	}

	if (FAILED(hr))
	{
		Log("Failed to convert DDS to RGBA8\n");
		return;
	}

	// 4. Receiving data after conversion
	const TexMetadata& finalMeta = rgbaImage.GetMetadata();
	const Image* finalImage = rgbaImage.GetImage(0, 0, 0);

	if (!finalImage)
	{
		Log("No image data after conversion\n");
		return;
	}

	// 5. Create a texture using Create (it works with u8)
	const int texIndex = Create(
		name,
		tType::flat,
		tFormat::u8,  // GUARANTEED TO WORK
		XMFLOAT2(static_cast<float>(finalMeta.width), static_cast<float>(finalMeta.height)),
		true,         // mipMaps
		false         // depth
	);

	if (texIndex < 0)
	{
		Log("Create() failed for texture\n");
		return;
	}

	// 6. CHECK that pTexture is not NULL
	if (Texture[texIndex].pTexture == nullptr)
	{
		Log("ERROR: pTexture is NULL after Create()!\n");
		return;
	}

	// 7. Copying the main level
	UINT rowPitch = static_cast<UINT>(finalMeta.width) * 4; // RGBA8 = 4 bytes per pixel

	context->UpdateSubresource(
		Texture[texIndex].pTexture,
		0,                      // Mip 0 only
		nullptr,
		finalImage->pixels,
		rowPitch,
		0
	);

	// 8. Generating mip-maps
	CreateMipMap(texIndex);

	Log("DDS loaded successfully (decompressed): ");
	Log(name.c_str());
	Log("\n");
}

void Textures::LoadPNGTexture(const std::string name, const wchar_t* filename)
{
	HRESULT hr;

	// 1. Initializing the WIC factory (created once)
	static ComPtr<IWICImagingFactory> wicFactory = nullptr;
	if (!wicFactory)
	{
		hr = CoCreateInstance(
			CLSID_WICImagingFactory,
			nullptr,
			CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&wicFactory)
		);

		if (FAILED(hr))
		{
			Log("Failed to create WIC factory\n");
			return;
		}
	}

	// 2. Creating a decoder for a file
	ComPtr<IWICBitmapDecoder> decoder;
	hr = wicFactory->CreateDecoderFromFilename(
		filename,
		nullptr,
		GENERIC_READ,
		WICDecodeMetadataCacheOnLoad,
		&decoder
	);

	if (FAILED(hr))
	{
		Log("Failed to create PNG decoder\n");
		return;
	}

	// 3. Getting the first frame (for PNG, this is the image itself)
	ComPtr<IWICBitmapFrameDecode> frame;
	hr = decoder->GetFrame(0, &frame);

	if (FAILED(hr))
	{
		Log("Failed to get PNG frame\n");
		return;
	}

	// 4. Getting the dimensions of the image
	UINT width, height;
	frame->GetSize(&width, &height);

	// 5. Getting the pixel format
	WICPixelFormatGUID pixelFormat;
	frame->GetPixelFormat(&pixelFormat);

	// 6. Convert to RGBA (if necessary)
	ComPtr<IWICFormatConverter> converter;
	hr = wicFactory->CreateFormatConverter(&converter);

	if (FAILED(hr))
	{
		Log("Failed to create format converter\n");
		return;
	}

	// Configuring the converter to convert to 32-bit RGBA
	hr = converter->Initialize(
		frame.Get(),
		GUID_WICPixelFormat32bppRGBA,  // Target format
		WICBitmapDitherTypeNone,
		nullptr,
		0.0f,
		WICBitmapPaletteTypeCustom
	);

	if (FAILED(hr))
	{
		Log("Failed to initialize converter\n");
		return;
	}

	// 7. Calculating the buffer size
	UINT rowPitch = width * 4; // 4 bytes per pixel (RGBA)
	UINT imageSize = rowPitch * height;

	// 8. Allocate memory and copy pixels
	std::unique_ptr<unsigned char[]> pixels(new unsigned char[imageSize]);

	hr = converter->CopyPixels(
		nullptr,                    // The whole region
		rowPitch,
		imageSize,
		pixels.get()
	);

	if (FAILED(hr))
	{
		Log("Failed to copy pixels\n");
		return;
	}

	// 9. Creating a texture
	const int texIndex = Create(
		name,
		tType::flat,
		tFormat::u8,  // PNG is always loaded as RGBA8
		XMFLOAT2(static_cast<float>(width), static_cast<float>(height)),
		true,         // mipMaps
		false         // depth
	);

	if (texIndex < 0)
	{
		Log("Create() failed for PNG texture\n");
		return;
	}

	// 10. Copying data to the texture
	context->UpdateSubresource(
		Texture[texIndex].pTexture,
		0,              // mip level 0
		nullptr,        // the whole region
		pixels.get(),   // data
		rowPitch,       // line step
		0               // layer step
	);

	// 11. Generating mip-maps
	CreateMipMap(texIndex);

	// Logging
	char logMsg[256];
	sprintf_s(logMsg, "PNG %s loaded: %dx%d, size: %d bytes\n", name.c_str(), width, height, imageSize);
	Log(logMsg);
}


Textures::tFormat Textures::GetTFormatFromDXGI(DXGI_FORMAT dxgiFormat)
{
	switch (dxgiFormat)
	{
	case DXGI_FORMAT_R8G8B8A8_UNORM:     return tFormat::u8;
	case DXGI_FORMAT_R8G8B8A8_SNORM:     return tFormat::s8;
	case DXGI_FORMAT_R16G16B16A16_FLOAT: return tFormat::s16;
	case DXGI_FORMAT_R32G32B32A32_FLOAT: return tFormat::s32;
	case DXGI_FORMAT_R8_SNORM:           return tFormat::r8;

	case DXGI_FORMAT_BC1_UNORM:          return tFormat::bc1;
	case DXGI_FORMAT_BC2_UNORM:          return tFormat::bc2;
	case DXGI_FORMAT_BC3_UNORM:          return tFormat::bc3;
	case DXGI_FORMAT_BC4_UNORM:          return tFormat::bc4;
	case DXGI_FORMAT_BC5_UNORM:          return tFormat::bc5;
	case DXGI_FORMAT_BC6H_UF16:          return tFormat::bc6h;
	case DXGI_FORMAT_BC7_UNORM:          return tFormat::bc7;

	default:
		Log("Unsupported DXGI format, falling back to u8\n");
		return tFormat::u8;
	}
}

DXGI_FORMAT Textures::WICToDXGIFormat(WICPixelFormatGUID& wicFormat)
{
	if (wicFormat == GUID_WICPixelFormat32bppRGBA)
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	else if (wicFormat == GUID_WICPixelFormat32bppBGRA)
		return DXGI_FORMAT_B8G8R8A8_UNORM;
	else if (wicFormat == GUID_WICPixelFormat24bppRGB)
		return DXGI_FORMAT_R8G8B8A8_UNORM; // Will be converted
	else if (wicFormat == GUID_WICPixelFormat24bppBGR)
		return DXGI_FORMAT_B8G8R8A8_UNORM; // Will be converted
	else if (wicFormat == GUID_WICPixelFormat8bppIndexed)
		return DXGI_FORMAT_R8G8B8A8_UNORM;
	else
		return DXGI_FORMAT_UNKNOWN;
}


std::tuple<int, int, int> Textures::GetCompressRes(RenderCompress compress)
{
	int uavIndex;
	int rtIndex;
	int cShader;

	if (compress == RenderCompress::none) {
		uavIndex = 11;
		rtIndex = 12;
		cShader = 1;
	}
	else {
		uavIndex = (int)compress * 2 + 1;
		rtIndex = (int)compress * 2 + 2;
		cShader = 0;
	}

	return { uavIndex, rtIndex, cShader };
}

//////////////////////////////////////////////////////////////////////////////////

IXAudio2* Audio::pXAudio2;
IXAudio2MasteringVoice* Audio::pMasteringVoice;
XAUDIO2_BUFFER Audio::buffer;
BYTE* Audio::channel[MAXCHANNELS];

int Audio::len = 44100 * 60 * 10;
int Audio::channelLen = 44100;

Audio::soundDesc Audio::Sounds[max_audio];
std::unordered_map<std::string, int> Audio::SoundName;

//std::list<IXAudio2SourceVoice*> Audio::activeVoices;

int Audio::soundsCount = 0;


void Audio::Init()
{
	IXAudio2SourceVoice* pSourceVoice;

	HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	if (FAILED(hr)) { /* Обработка ошибки */ }

	hr = XAudio2Create(&pXAudio2, 0);
	if (FAILED(hr)) { /* Обработка ошибки */ }

	hr = pXAudio2->CreateMasteringVoice(&pMasteringVoice);
	if (FAILED(hr)) { /* Обработка ошибки */ }

	/*for (int x = 0; x < MAXCHANNELS - 1; x++)
	{
		channel[x] = new BYTE[channelLen * 2 * 2];
		ZeroMemory(channel[x], channelLen * 2 * 2);
	}

	channel[MAXCHANNELS - 1] = new BYTE[len * 2 * 2];
	ZeroMemory(channel[MAXCHANNELS - 1], len * 2 * 2);

	WAVEFORMATEX waveformat;
	waveformat.wFormatTag = WAVE_FORMAT_PCM;
	waveformat.nChannels = 2;
	waveformat.nSamplesPerSec = 44100;
	waveformat.nAvgBytesPerSec = 44100 * 2 * 2;
	waveformat.nBlockAlign = 2 * 16 / 8;
	waveformat.wBitsPerSample = 16;
	waveformat.cbSize = 0;

	hr = pXAudio2->CreateSourceVoice(&pSourceVoice, &waveformat);

	ZeroMemory(&buffer, sizeof(buffer));
	buffer.AudioBytes = 2 * 2 * len;
	buffer.pAudioData = channel[MAXCHANNELS - 1];
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	buffer.PlayBegin = 0;
	buffer.PlayLength = 0;

	hr = pSourceVoice->SubmitSourceBuffer(&buffer);
	pSourceVoice->Stop(0, 0);*/
}


void Audio::Release() {
	//// Сначала уничтожаем все активные голоса
	//for (auto& voice : activeVoices) {
	//	if (voice) {
	//		voice->DestroyVoice();
	//	}
	//}
	//activeVoices.clear();

	// Затем освобождаем буферы каналов
	/*for (int x = 0; x < MAXCHANNELS; x++) {
		if (channel[x]) {
			delete[] channel[x];
			channel[x] = nullptr;
		}
	}*/

	if (pMasteringVoice) {
		pMasteringVoice->DestroyVoice();
	}
	if (pXAudio2) {
		pXAudio2->StopEngine();
		pXAudio2->Release();
	}
}


IXAudio2SourceVoice* Audio::Play(int soundIndex) {
	if (soundIndex < 0 || soundIndex >= soundsCount) return nullptr;

	soundDesc& sound = Sounds[soundIndex];
	if (sound.data.empty()) return nullptr;

	IXAudio2SourceVoice* pVoice = nullptr;
	HRESULT hr = pXAudio2->CreateSourceVoice(&pVoice, &sound.format);
	if (FAILED(hr)) return nullptr;

	XAUDIO2_BUFFER voiceBuffer = {};
	voiceBuffer.pAudioData = sound.data.data();   // указатель на данные в массиве
	voiceBuffer.AudioBytes = (UINT32)sound.data.size();
	voiceBuffer.Flags = XAUDIO2_END_OF_STREAM;

	hr = pVoice->SubmitSourceBuffer(&voiceBuffer);
	if (FAILED(hr)) {
		pVoice->DestroyVoice();
		return nullptr;
	}

	pVoice->Start(0);
	//activeVoices.push_back(pVoice);

	return pVoice;
}

// Воспроизведение по имени (использует SoundName)
IXAudio2SourceVoice* Audio::Play(const std::string& name) {
	if (name.empty()) return nullptr;

	auto it = SoundName.find(name);
	if (it != SoundName.end()) {
		return Play(it->second);
	}

	return nullptr;
}


//// Очистка отработавших голосов — вызывайте каждый кадр
//void Audio::UpdateVoices() {
//	for (auto it = activeVoices.begin(); it != activeVoices.end(); ) {
//		if (!IsPlaying(*it)) {
//			DeleteVoice(*it);
//			it = activeVoices.erase(it);
//		}
//		else {
//			++it;
//		}
//	}
//}


void Audio::DeleteVoice(IXAudio2SourceVoice* pVoice) {
	pVoice->DestroyVoice();
}


bool Audio::IsPlaying(IXAudio2SourceVoice* pVoice) {
	XAUDIO2_VOICE_STATE state;
	pVoice->GetState(&state);
	return state.BuffersQueued > 0;
}


void Audio::LoadWavFile(const std::string name, const char* filename) {
	if (soundsCount >= max_audio) {
		Log("Cannot load sound: limit (");
		Log(std::to_string(max_audio).c_str());
		Log(") has reached\n");
		return;
	}

	int curSnd = soundsCount++;
	SoundName[name] = curSnd;

	soundDesc& sound = Sounds[curSnd];

	std::ifstream file(filename, std::ios::binary);
	if (!file.is_open()) {
		soundsCount--; // откатываем счётчик
		return;
	}

	RIFF_HEADER riffHeader;
	WAVE_FORMAT waveFormatHeader;
	WAVE_DATA waveDataHeader;

	file.read((char*)&riffHeader, sizeof(RIFF_HEADER));
	if (riffHeader.chunkId[0] != 'R' || riffHeader.chunkId[1] != 'I' ||
		riffHeader.chunkId[2] != 'F' || riffHeader.chunkId[3] != 'F' ||
		riffHeader.format[0] != 'W' || riffHeader.format[1] != 'A' ||
		riffHeader.format[2] != 'V' || riffHeader.format[3] != 'E') {
		soundsCount--;
		return;
	}

	bool fmtFound = false;
	while (!fmtFound && !file.eof()) {
		file.read((char*)&waveFormatHeader, sizeof(WAVE_FORMAT));
		if (waveFormatHeader.subChunkId[0] == 'f' && waveFormatHeader.subChunkId[1] == 'm' &&
			waveFormatHeader.subChunkId[2] == 't' && waveFormatHeader.subChunkId[3] == ' ') {
			fmtFound = true;
			if (waveFormatHeader.subChunkSize > sizeof(WAVE_FORMAT) - 8) {
				file.seekg(waveFormatHeader.subChunkSize - (sizeof(WAVE_FORMAT) - 8), std::ios::cur);
			}
		}
		else {
			file.seekg(waveFormatHeader.subChunkSize, std::ios::cur);
		}
	}

	if (!fmtFound) { soundsCount--; return; }

	bool dataFound = false;
	while (!dataFound && !file.eof()) {
		file.read((char*)&waveDataHeader, sizeof(WAVE_DATA));
		if (waveDataHeader.subChunkId[0] == 'd' && waveDataHeader.subChunkId[1] == 'a' &&
			waveDataHeader.subChunkId[2] == 't' && waveDataHeader.subChunkId[3] == 'a') {
			dataFound = true;
		}
		else {
			file.seekg(waveDataHeader.subChunkSize, std::ios::cur);
		}
	}

	if (!dataFound) { soundsCount--; return; }

	// Заполняем формат в структуре sound
	sound.format.wFormatTag = WAVE_FORMAT_PCM;
	sound.format.nChannels = waveFormatHeader.numChannels;
	sound.format.nSamplesPerSec = waveFormatHeader.sampleRate;
	sound.format.wBitsPerSample = waveFormatHeader.bitsPerSample;
	sound.format.nBlockAlign = waveFormatHeader.blockAlign;
	sound.format.nAvgBytesPerSec = waveFormatHeader.byteRate;
	sound.format.cbSize = 0;

	// Читаем данные прямо в sound.data
	sound.data.resize(waveDataHeader.subChunkSize);
	file.read((char*)sound.data.data(), waveDataHeader.subChunkSize);

	file.close();
}


void Audio::LoadOggFile(const std::string& name, const char* filename) {
	if (soundsCount >= max_audio) {
		Log("Cannot load sound: limit (");
		Log(std::to_string(max_audio).c_str());
		Log(") has reached\n");
		return;
	}

	// Читаем весь файл в память
	std::ifstream file(filename, std::ios::binary | std::ios::ate);
	if (!file.is_open()) {
		Log("Cannot open OGG file\n");
		return;
	}

	std::streamsize fileSize = file.tellg();
	file.seekg(0, std::ios::beg);

	std::vector<BYTE> fileData(fileSize);
	file.read((char*)fileData.data(), fileSize);
	file.close();

	// Настройка для чтения из памяти
	OggMemoryFile memFile;
	memFile.data = fileData.data();
	memFile.size = fileSize;
	memFile.pos = 0;

	OggVorbis_File vf;
	int result = ov_open_callbacks(&memFile, &vf, nullptr, 0, OV_CALLBACKS_MEMORY);
	if (result != 0) {
		Log("Not a valid Ogg Vorbis file\n");
		return;
	}

	// Получаем информацию о потоке
	vorbis_info* vi = ov_info(&vf, -1);
	if (!vi) {
		ov_clear(&vf);
		return;
	}

	int numChannels = vi->channels;
	int sampleRate = (int)vi->rate;
	int bitsPerSample = 16; // Будем декодировать в 16 бит

	// Выделяем буфер для PCM данных (максимум 1 секунда за раз)
	const size_t bufferSize = sampleRate * numChannels * (bitsPerSample / 8); // 1 сек
	std::vector<short> pcmBuffer(bufferSize);

	std::vector<BYTE> pcmData; // Сюда соберём весь PCM
	int bitstream = 0;
	long bytesRead = 0;

	// Декодируем весь файл
	while (true) {
		bytesRead = ov_read(&vf, (char*)pcmBuffer.data(),
			(int)(bufferSize * sizeof(short)), 0, 2, 1, &bitstream);
		if (bytesRead <= 0) break; // EOF или ошибка

		size_t oldSize = pcmData.size();
		pcmData.resize(oldSize + bytesRead);
		memcpy(pcmData.data() + oldSize, pcmBuffer.data(), bytesRead);
	}

	ov_clear(&vf);

	if (pcmData.empty()) {
		Log("No audio data decoded\n");
		return;
	}

	// Сохраняем в наш массив звуков
	int curSnd = soundsCount++;
	SoundName[name] = curSnd;

	soundDesc& sound = Sounds[curSnd];
	sound.data = std::move(pcmData);

	// Заполняем WAVEFORMATEX
	sound.format.wFormatTag = WAVE_FORMAT_PCM;
	sound.format.nChannels = numChannels;
	sound.format.nSamplesPerSec = sampleRate;
	sound.format.wBitsPerSample = bitsPerSample;
	sound.format.nBlockAlign = numChannels * bitsPerSample / 8;
	sound.format.nAvgBytesPerSec = sampleRate * sound.format.nBlockAlign;
	sound.format.cbSize = 0;
}

//////////////////////////////////////////////////////////////////////////////////

D3D11_BUFFER_DESC Models::vertexBufferDesc, Models::indexBufferDesc;
D3D11_SUBRESOURCE_DATA Models::vertexData, Models::indexData;

Models::modelDesc Models::Model[max_models];
int Models::modelsCount = 0;

int Models::vertexCount;
int Models::indexCount;

uint64_t Models::GetFileModTime(const char* filename) {
	struct _stat64 fileStat;
	if (_stat64(filename, &fileStat) == 0) {
		return fileStat.st_mtime;
	}
	return 0;
}

std::string Models::GetCacheFileName(const char* shaderName) {
	std::string fullPath(shaderName);
	size_t lastSlash = fullPath.find_last_of("\\/");
	std::string fileName = (lastSlash != std::string::npos) ? fullPath.substr(lastSlash + 1) : fullPath;

	size_t lastDot = fileName.find_last_of(".");
	std::string baseName = (lastDot != std::string::npos) ? fileName.substr(0, lastDot) : fileName;

	std::string cacheName = baseName + ".cache";

	char cachePathA[MAX_PATH];
	WideCharToMultiByte(CP_ACP, 0, L"..\\dx11minimal\\Resourses\\Models\\cache\\", -1, cachePathA, MAX_PATH, NULL, NULL);

	return std::string(cachePathA) + cacheName;
}

void Models::CreateModel(int i, VertexType* vertices, unsigned long* indices)
{
	HRESULT result;

	// Set up the description of the static vertex buffer.
	vertexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	vertexBufferDesc.ByteWidth = sizeof(VertexType) * vertexCount;
	vertexBufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	vertexBufferDesc.CPUAccessFlags = 0;
	vertexBufferDesc.MiscFlags = 0;
	vertexBufferDesc.StructureByteStride = 0;

	// Give the subresource structure a pointer to the vertex data.
	vertexData.pSysMem = vertices;
	vertexData.SysMemPitch = 0;
	vertexData.SysMemSlicePitch = 0;

	result = device->CreateBuffer(&vertexBufferDesc, &vertexData, &Model[i].vertexBuffer);
	if (FAILED(result))
	{
		Log("Failed to create vertex buffer for the model\n");
		return;
	}

	// Set up the description of the static index buffer.
	indexBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	indexBufferDesc.ByteWidth = sizeof(unsigned long) * indexCount;
	indexBufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	indexBufferDesc.CPUAccessFlags = 0;
	indexBufferDesc.MiscFlags = 0;
	indexBufferDesc.StructureByteStride = 0;

	// Give the subresource structure a pointer to the index data.
	indexData.pSysMem = indices;
	indexData.SysMemPitch = 0;
	indexData.SysMemSlicePitch = 0;

	result = device->CreateBuffer(&indexBufferDesc, &indexData, &Model[i].indexBuffer);
	if (FAILED(result))
	{
		Log("Failed to create index buffer for the model\n");
		return;
	}
}

void Models::Create(int i, VertexType* vertices, unsigned long* indices)
{
	modelsCount = max(i, modelsCount + 1);

	ZeroMemory(&vertexBufferDesc, sizeof(vertexBufferDesc));
	ZeroMemory(&indexBufferDesc, sizeof(indexBufferDesc));
	ZeroMemory(&vertexData, sizeof(vertexData));
	ZeroMemory(&indexData, sizeof(indexData));

	Model[i].indexes = indexCount;

	CreateModel(i, vertices, indices);
}

void Models::LoadTxtModel(const char* filename, bool vertexOnly)
{
	std::ifstream fin;
	char input;

	fin.open(filename);

	if (fin.fail())
	{
		Log("Failed to read the txt model file\n");
		return;
	}

	fin.get(input);
	while (input != ':')
	{
		fin.get(input);
	}

	fin >> vertexCount;
	indexCount = vertexCount;

	ModelType* model = new ModelType[vertexCount];

	fin.get(input);
	while (input != ':')
	{
		fin.get(input);
	}
	fin.get(input);
	fin.get(input);

	// Read in the vertex data.
	for (int i = 0; i < vertexCount; i++)
	{
		fin >> model[i].x >> model[i].y >> model[i].z;
		if (!vertexOnly) {
			fin >> model[i].tu >> model[i].tv;
			fin >> model[i].nx >> model[i].ny >> model[i].nz;
		}
	}

	fin.close();

	VertexType* vertices;
	unsigned long* indices;

	indexCount = vertexCount;

	vertices = new VertexType[vertexCount];
	indices = new unsigned long[indexCount];

	// Load the vertex array and index array with data.
	for (int i = 0; i < vertexCount; i++)
	{
		vertices[i].position = XMFLOAT3(model[i].x, model[i].y, model[i].z);
		vertices[i].texture = XMFLOAT2(model[i].tu, model[i].tv);
		vertices[i].normal = XMFLOAT3(model[i].nx, model[i].ny, model[i].nz);

		indices[i] = i;
	}

	Create(modelsCount, vertices, indices);

	delete[] vertices;
	vertices = 0;

	delete[] indices;
	indices = 0;

	delete[] model;
	model = 0;

	Log("Model txt file was read succesfully\n");
}

void Models::LoadGltfModel(const char* filename)
{
	std::ifstream fin;
	char input;

	int openedBrackets = 1;

	fin.open(filename);

	if (fin.fail())
	{
		Log("Failed to read the gltf model file\n");
		return;
	}

	fin.get(input);
	while (openedBrackets > 0)
	{
		fin.get(input);

		if (input == '{') {
			openedBrackets++;
		}
		else if (input == '}') {
			openedBrackets--;
		}
		else {

			if (input == '"') {

			}

		}

		Log(&input);
	}

	fin.close();

	Log("Model glTF file was read succesfully\n");
}

void Models::LoadObjModel(const char* filename, bool vertexOnly)
{
	// Checking if cash exists
	std::string cacheFilename = GetCacheFileName(filename);
	uint64_t sourceTime = GetFileModTime(filename);

	// Trying to load from cash
	std::ifstream cacheFile(cacheFilename, std::ios::binary);
	if (cacheFile && sourceTime != 0) {
		CacheHeader header;
		cacheFile.read((char*)&header, sizeof(header));

		// Checking cash valide
		if (header.version == 1 &&
			header.sourceFileTime == sourceTime &&
			header.vertexStride == sizeof(VertexType)) {

			// Loading vericles
			vertexCount = header.vertexCount;
			indexCount = header.indexCount;

			VertexType* vertices = new VertexType[vertexCount];
			unsigned long* idxArray = new unsigned long[indexCount];

			cacheFile.read((char*)vertices, vertexCount * sizeof(VertexType));
			cacheFile.read((char*)idxArray, indexCount * sizeof(unsigned long));

			// Creating DirectX buffers
			Create(modelsCount, vertices, idxArray);

			delete[] vertices;
			delete[] idxArray;

			cacheFile.close();

			Log("Model loaded from cache: ");
			Log(filename);
			Log("\n");

			return;
		}
		cacheFile.close();
	}

	// If cash doesn't exist or expired then reading .obj file
	std::ifstream fin(filename);
	if (!fin) {
		Log("Failed to read the obj model file\n");
		return;
	}

	std::vector<XMFLOAT3> positions;   // v
	std::vector<XMFLOAT2> texcoords;   // vt
	std::vector<XMFLOAT3> normals;     // vn

	std::string prefix;
	while (fin >> prefix) {
		if (prefix == "v") {
			XMFLOAT3 p;
			fin >> p.x >> p.y >> p.z;
			positions.push_back(p);
		}
		else if (!vertexOnly && prefix == "vt") {
			XMFLOAT2 t;
			fin >> t.x >> t.y;
			texcoords.push_back(t);
		}
		else if (!vertexOnly && prefix == "vn") {
			XMFLOAT3 n;
			fin >> n.x >> n.y >> n.z;
			normals.push_back(n);
		}
		else if (prefix == "f") {
			break;
		}
	}

	std::vector<VertexType> uniqueVertices;   // final vertex buffer data
	std::vector<unsigned long> indices;       // final index buffer
	std::unordered_map<std::tuple<int, int, int>, unsigned int, VertexKeyHash> vertexMap;

	// Helper to convert OBJ index (1-based, may be negative) to 0-based vector index
	auto resolveIndex = [](int idx, size_t size) -> int {
		if (idx > 0) return idx - 1;
		if (idx < 0) return (int)size + idx;   // negative means relative to end
		return -1;                             // missing index (0 or empty)
		};
	std::string line;
	do {
		if (prefix != "f") {
			// Not a face line - read next line and continue
			getline(fin, line);
			fin >> prefix;
			continue;
		}

		// Read the whole face line
		getline(fin, line);
		std::istringstream iss(line);
		std::string vertexSpec;

		while (iss >> vertexSpec) {
			// Split vertex specification (e.g., "1/2/3" or "1//2")
			std::vector<std::string> parts = split(vertexSpec, "/");
			// parts[0] = v, parts[1] = vt, parts[2] = vn  (some may be empty)

			int vIdx = -1, vtIdx = -1, vnIdx = -1;

			// Position index (always present in valid OBJ)
			if (!parts.empty() && !parts[0].empty())
				vIdx = stoi(parts[0]);

			// Texture coordinate index
			if (parts.size() > 1 && !parts[1].empty())
				vtIdx = stoi(parts[1]);

			// Normal index
			if (parts.size() > 2 && !parts[2].empty())
				vnIdx = stoi(parts[2]);

			// Convert to 0-based and clamp to valid range
			int posIndex = resolveIndex(vIdx, positions.size());
			if (posIndex < 0 || posIndex >= (int)positions.size())
				continue; // invalid position - skip this vertex

			int texIndex = -1;
			if (!vertexOnly && vtIdx != -1) {
				texIndex = resolveIndex(vtIdx, texcoords.size());
				if (texIndex < 0 || texIndex >= (int)texcoords.size())
					texIndex = -1; // invalid - treat as missing
			}

			int normIndex = -1;
			if (!vertexOnly && vnIdx != -1) {
				normIndex = resolveIndex(vnIdx, normals.size());
				if (normIndex < 0 || normIndex >= (int)normals.size())
					normIndex = -1;
			}

			// Create unique key: (position index, texcoord index, normal index)
			// Use -1 for missing attributes.
			auto key = std::make_tuple(posIndex, texIndex, normIndex);

			auto it = vertexMap.find(key);
			if (it == vertexMap.end()) {
				// New unique vertex - create it
				VertexType vert;

				// Position (always present)
				vert.position = positions[posIndex];

				// Texture coordinate (or default 0,0)
				if (!vertexOnly && texIndex >= 0)
					vert.texture = texcoords[texIndex];
				else
					vert.texture = XMFLOAT2(0.0f, 0.0f);

				// Normal (or default 0,0,0)
				if (!vertexOnly && normIndex >= 0)
					vert.normal = normals[normIndex];
				else
					vert.normal = XMFLOAT3(0.0f, 0.0f, 0.0f);

				unsigned int newIndex = (unsigned int)uniqueVertices.size();
				uniqueVertices.push_back(vert);
				vertexMap[key] = newIndex;
				indices.push_back(newIndex);
			}
			else {
				// Reuse existing vertex
				indices.push_back(it->second);
			}
		}

		fin >> prefix;
	} while (!fin.eof() && prefix == "f");

	fin.close();

	// Create DirectX buffers
	vertexCount = (int)uniqueVertices.size();
	indexCount = (int)indices.size();

	VertexType* vertices = new VertexType[vertexCount];
	unsigned long* idxArray = new unsigned long[indexCount];

	for (int i = 0; i < vertexCount; ++i)
		vertices[i] = uniqueVertices[i];

	for (int i = 0; i < indexCount; ++i)
		idxArray[i] = indices[i];

	Create(modelsCount, vertices, idxArray);

	// Saving cash
	std::ofstream outCache(cacheFilename, std::ios::binary);
	if (outCache) {
		CacheHeader header;
		header.sourceFileTime = sourceTime;
		header.vertexCount = vertexCount;
		header.indexCount = indexCount;
		header.vertexStride = sizeof(VertexType);
		header.version = 1;

		outCache.write((char*)&header, sizeof(header));
		outCache.write((char*)vertices, vertexCount * sizeof(VertexType));
		outCache.write((char*)idxArray, indexCount * sizeof(unsigned long));
		outCache.close();

		Log("Model cached to: ");
		Log(cacheFilename.c_str());
		Log("\n");
	}

	delete[] vertices;
	delete[] idxArray;

	Log("Model obj file was read successfully\n");
}

bool Models::LoadSkinnedAnimations(const char* filename, std::vector<AnimationClip>& outAnimations, Skeleton* outSourceSkeleton)
{
	SkinnedMesh dummyMesh;
	Skeleton loadedSkeleton;
	std::vector<AnimationClip> loadedAnimations;

	GLTFLoader loader;
	const bool ok = loader.Load(filename, dummyMesh, loadedSkeleton, loadedAnimations);
	if (!ok)
	{
		Log("Failed to read skinned glTF animation file\n");
		return false;
	}

	if (outSourceSkeleton)
	{
		*outSourceSkeleton = std::move(loadedSkeleton);
	}

	outAnimations = std::move(loadedAnimations);
	return true;
}

bool Models::LoadAndRemapAnimations(const char* filename, const Skeleton& targetSkeleton, std::vector<AnimationClip>& outAnimations, bool append)
{
	Skeleton sourceSkeleton;
	std::vector<AnimationClip> sourceAnimations;
	if (!LoadSkinnedAnimations(filename, sourceAnimations, &sourceSkeleton))
	{
		return false;
	}

	if (sourceAnimations.empty())
	{
		Log("No animation clips found in source file\n");
		return false;
	}

	if (AnimationRetarget::CanUseAnimationDirectly(sourceSkeleton, targetSkeleton))
	{
		if (!append)
		{
			outAnimations.clear();
		}

		outAnimations.insert(outAnimations.end(), sourceAnimations.begin(), sourceAnimations.end());
		return true;
	}

	std::vector<int> sourceToTargetJointMap;
	if (!AnimationRetarget::BuildSourceToTargetJointMap(sourceSkeleton, targetSkeleton, sourceToTargetJointMap))
	{
		Log("Skeletons are incompatible for animation remap\n");
		return false;
	}

	std::vector<AnimationClip> remappedAnimations;
	if (!AnimationRetarget::RemapAnimationsToSkeleton(sourceAnimations, sourceToTargetJointMap, remappedAnimations))
	{
		Log("Failed to remap animation clips to target skeleton\n");
		return false;
	}

	if (!append)
	{
		outAnimations.clear();
	}

	outAnimations.insert(outAnimations.end(), remappedAnimations.begin(), remappedAnimations.end());
	return true;
}
bool Models::LoadSkinnedModel(const char* filename, SkinnedMesh& outMesh, Skeleton& outSkeleton, std::vector<AnimationClip>& outAnimations)
{
	outMesh.vertices.clear();
	outMesh.indices.clear();
	outMesh.gpuModelIndex = -1;
	outSkeleton.joints.clear();
	outAnimations.clear();

	GLTFLoader loader;
	const bool ok = loader.Load(filename, outMesh, outSkeleton, outAnimations);
	if (!ok)
	{
		Log("Failed to read skinned glTF model file\n");
		return false;
	}

	outMesh.UploadToGPU();
	if (outMesh.gpuModelIndex < 0)
	{
		Log("Failed to upload skinned model to GPU\n");
		return false;
	}

	Log("Skinned model glTF file was read succesfully\n");
	return true;
}

bool Models::LoadSkinnedModel(const char* filename, SkinnedMesh& outMesh, Skeleton& outSkeleton, AnimationClip& outAnimation)
{
	std::vector<AnimationClip> animations;
	if (!LoadSkinnedModel(filename, outMesh, outSkeleton, animations))
	{
		return false;
	}

	if (!animations.empty())
	{
		outAnimation = animations[0];
	}
	else
	{
		outAnimation = AnimationClip{};
	}

	return true;
}

void Models::Init()
{
	EnsureCacheDirectoryExists(L"..\\dx11minimal\\Resourses\\Models\\cache");
}

//////////////////////////////////////////////////////////////////////////////////

Shaders::VertexShader Shaders::VS[shaderCount];
Shaders::PixelShader Shaders::PS[shaderCount];
Shaders::GeometryShader Shaders::GS[shaderCount];
Shaders::ComputeShader Shaders::CS[shaderCount];

ID3DBlob* Shaders::pErrorBlob;
wchar_t Shaders::shaderPathW[MAX_PATH];
wchar_t Shaders::cachePathW[MAX_PATH];

int Shaders::currentVS = 0;
int Shaders::currentPS = 0;
int Shaders::currentGS = 0;
int Shaders::currentCS = 0;

LPCWSTR Shaders::nameToPatchLPCWSTR(const char* path)
{
	int len = MultiByteToWideChar(CP_ACP, 0, path, -1, NULL, 0);
	MultiByteToWideChar(CP_ACP, 0, path, -1, shaderPathW, len);

	return shaderPathW;
}

void Shaders::CompilerLog(LPCWSTR source, HRESULT hr, const char* message)
{
	if (FAILED(hr))
	{
		if (pErrorBlob)
		{
			Log((char*)pErrorBlob->GetBufferPointer());
			pErrorBlob->Release();
			pErrorBlob = nullptr;
		}
		else
		{
			char shaderName[1024] = {};
			WideCharToMultiByte(CP_ACP, 0, source, -1, shaderName, sizeof(shaderName), NULL, NULL);
			Log("Shader compile failed (no error blob): ");
			Log(shaderName);
			Log("\n");
		}
	}
	else
	{
		char shaderName[1024];
		WideCharToMultiByte(CP_ACP, NULL, source, -1, shaderName, sizeof(shaderName), NULL, NULL);

		Log(message);
		Log((char*)shaderName);
		Log("\n");
	}
}

const char* Shaders::GetBuildConfig() {
#ifdef _DEBUG
	return "_debug";
#else
	return "_release";
#endif
}

std::string Shaders::GetCacheFileName(const char* shaderName, const char* shaderType) {
	std::string fullPath(shaderName);
	size_t lastSlash = fullPath.find_last_of("\\/");
	std::string fileName = (lastSlash != std::string::npos) ? fullPath.substr(lastSlash + 1) : fullPath;

	size_t lastDot = fileName.find_last_of(".");
	std::string baseName = (lastDot != std::string::npos) ? fileName.substr(0, lastDot) : fileName;

	std::string cacheName = baseName + "_" + shaderType + GetBuildConfig() + ".cso";

	char cachePathA[MAX_PATH];
	WideCharToMultiByte(CP_ACP, 0, L"..\\dx11minimal\\Shaders\\cache\\", -1, cachePathA, MAX_PATH, NULL, NULL);

	return std::string(cachePathA) + cacheName;
}

bool Shaders::IsCacheValid(const char* shaderName, const char* shaderType) {
	std::string cacheFile = GetCacheFileName(shaderName, shaderType);

	time_t sourceModTime;
	if (!GetFileModificationTime(shaderName, sourceModTime)) {
		Log("Warning: Cannot get source file modification time\n");
		return false;
	}

	time_t cacheModTime;
	if (!GetFileModificationTime(cacheFile.c_str(), cacheModTime)) {
		return false;
	}

	bool isValid = cacheModTime >= sourceModTime - 1;

	if (!isValid) {
		Log("Cache outdated for ");
		Log(shaderName);
		Log("\n");
	}

	return isValid;
}

bool Shaders::LoadShaderFromCache(const char* shaderName, const char* shaderType, void** shader, ID3DBlob** blob) {
	if (!IsCacheValid(shaderName, shaderType)) {
		return false;
	}

	std::string cacheFile = GetCacheFileName(shaderName, shaderType);

	// Opening file
	std::ifstream file(cacheFile, std::ios::binary | std::ios::ate);
	if (!file.is_open()) {
		return false;
	}

	// Getting file size
	size_t size = static_cast<size_t>(file.tellg());
	file.seekg(0, std::ios::beg);

	// Creating data buffer
	std::vector<char> buffer(size);
	if (!file.read(buffer.data(), size)) {
		file.close();
		return false;
	}
	file.close();

	// Creating ID3DBlob out from data
	HRESULT hr = D3DCreateBlob(size, blob);
	if (FAILED(hr)) {
		return false;
	}

	memcpy((*blob)->GetBufferPointer(), buffer.data(), size);

	// Creating shader
	if (strcmp(shaderType, "VS") == 0) {
		hr = device->CreateVertexShader((*blob)->GetBufferPointer(), (*blob)->GetBufferSize(), NULL, (ID3D11VertexShader**)shader);
	}
	else if (strcmp(shaderType, "PS") == 0) {
		hr = device->CreatePixelShader((*blob)->GetBufferPointer(), (*blob)->GetBufferSize(), NULL, (ID3D11PixelShader**)shader);
	}
	else if (strcmp(shaderType, "GS") == 0) {
		hr = device->CreateGeometryShader((*blob)->GetBufferPointer(), (*blob)->GetBufferSize(), NULL, (ID3D11GeometryShader**)shader);
	}
	else if (strcmp(shaderType, "CS") == 0) {
		hr = device->CreateComputeShader((*blob)->GetBufferPointer(), (*blob)->GetBufferSize(), NULL, (ID3D11ComputeShader**)shader);
	}

	if (FAILED(hr)) {
		(*blob)->Release();
		*blob = nullptr;
		return false;
	}

	char logMsg[256];
	sprintf_s(logMsg, "Loaded %s from cache: %s\n", shaderType, cacheFile.c_str());
	Log(logMsg);

	return true;
}

bool Shaders::SaveShaderToCache(const char* shaderName, const char* shaderType, ID3DBlob* blob) {
	EnsureCacheDirectoryExists(L"..\\dx11minimal\\Shaders\\cache");

	std::string cacheFile = GetCacheFileName(shaderName, shaderType);

	// Open file for writing
	std::ofstream file(cacheFile, std::ios::binary);
	if (!file.is_open()) {
		return false;
	}

	// Writing shader data
	file.write(static_cast<char*>(blob->GetBufferPointer()), blob->GetBufferSize());
	file.close();

	char logMsg[256];
	sprintf_s(logMsg, "Saved %s to cache: %s\n", shaderType, cacheFile.c_str());
	Log(logMsg);

	return true;
}

void Shaders::CreateVS(int i, LPCWSTR name)
{
	HRESULT hr;
	char shaderNameA[1024];
	WideCharToMultiByte(CP_ACP, NULL, name, -1, shaderNameA, sizeof(shaderNameA), NULL, NULL);

	if (LoadShaderFromCache(shaderNameA, "VS", (void**)&VS[i].vShader, &VS[i].pBlob)) {
		return;
	}

	Log("Compiling vertex shader (not found in cache)...\n");

	hr = D3DCompileFromFile(name, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, "VS", "vs_5_0",
#ifdef _DEBUG
		D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION,
#else
		D3DCOMPILE_OPTIMIZATION_LEVEL3,
#endif
		NULL, &VS[i].pBlob, &pErrorBlob);

	Shaders::CompilerLog(name, hr, "vertex shader compiled: ");

	if (hr == S_OK)
	{
		hr = device->CreateVertexShader(VS[i].pBlob->GetBufferPointer(), VS[i].pBlob->GetBufferSize(), NULL, &VS[i].vShader);
		SaveShaderToCache(shaderNameA, "VS", VS[i].pBlob);
	}
}

void Shaders::CreatePS(int i, LPCWSTR name)
{
	HRESULT hr;
	char shaderNameA[1024];
	WideCharToMultiByte(CP_ACP, NULL, name, -1, shaderNameA, sizeof(shaderNameA), NULL, NULL);

	if (LoadShaderFromCache(shaderNameA, "PS", (void**)&PS[i].pShader, &PS[i].pBlob)) {
		return;
	}

	Log("Compiling pixel shader (not found in cache)...\n");

	hr = D3DCompileFromFile(name, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, "PS", "ps_5_0",
#ifdef _DEBUG
		D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION,
#else
		D3DCOMPILE_OPTIMIZATION_LEVEL3,
#endif
		NULL, &PS[i].pBlob, &pErrorBlob);

	Shaders::CompilerLog(name, hr, "pixel shader compiled: ");

	if (hr == S_OK)
	{
		hr = device->CreatePixelShader(PS[i].pBlob->GetBufferPointer(), PS[i].pBlob->GetBufferSize(), NULL, &PS[i].pShader);
		SaveShaderToCache(shaderNameA, "PS", PS[i].pBlob);
	}
}

void Shaders::CreateGS(int i, LPCWSTR name)
{
	HRESULT hr;
	char shaderNameA[1024];
	WideCharToMultiByte(CP_ACP, NULL, name, -1, shaderNameA, sizeof(shaderNameA), NULL, NULL);

	if (LoadShaderFromCache(shaderNameA, "GS", (void**)&GS[i].gShader, &GS[i].pBlob)) {
		return;
	}

	Log("Compiling geometry shader (not found in cache)...\n");

	hr = D3DCompileFromFile(name, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, "GS", "gs_5_0",
#ifdef _DEBUG
		D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION,
#else
		D3DCOMPILE_OPTIMIZATION_LEVEL3,
#endif
		NULL, &GS[i].pBlob, &pErrorBlob);

	Shaders::CompilerLog(name, hr, "geometry shader compiled: ");

	if (hr == S_OK)
	{
		hr = device->CreateGeometryShader(GS[i].pBlob->GetBufferPointer(), GS[i].pBlob->GetBufferSize(), NULL, &GS[i].gShader);
		SaveShaderToCache(shaderNameA, "GS", GS[i].pBlob);
	}
}

void Shaders::CreateCS(int i, LPCWSTR name)
{
	HRESULT hr;
	char shaderNameA[1024];
	WideCharToMultiByte(CP_ACP, NULL, name, -1, shaderNameA, sizeof(shaderNameA), NULL, NULL);

	if (LoadShaderFromCache(shaderNameA, "CS", (void**)&CS[i].cShader, &CS[i].pBlob)) {
		return;
	}

	Log("Compiling compute shader (not found in cache)...\n");

	hr = D3DCompileFromFile(name, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, "CS", "cs_5_0",
#ifdef _DEBUG
		D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION,
#else
		D3DCOMPILE_OPTIMIZATION_LEVEL3,
#endif
		NULL, &CS[i].pBlob, &pErrorBlob);

	Shaders::CompilerLog(name, hr, "compute shader compiled: ");

	if (hr == S_OK)
	{
		hr = device->CreateComputeShader(CS[i].pBlob->GetBufferPointer(), CS[i].pBlob->GetBufferSize(), NULL, &CS[i].cShader);
		SaveShaderToCache(shaderNameA, "CS", CS[i].pBlob);
	}
}

void Shaders::Init()
{
	EnsureCacheDirectoryExists(L"..\\dx11minimal\\Shaders\\cache");

	Shaders::CreateVS(0, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\VS.shader"));
	Shaders::CreatePS(0, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PS.shader"));

	Shaders::CreateVS(1, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\VSS.shader"));
	Shaders::CreatePS(1, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PSS.shader"));

	Shaders::CreateVS(2, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\VSFS.shader"));
	Shaders::CreatePS(2, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PSFS.shader"));

	Shaders::CreateVS(3, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SpaceStars_VS.shader"));
	Shaders::CreatePS(3, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SpaceStars_PS.shader"));

	Shaders::CreateVS(4, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarLink_VS.shader"));
	Shaders::CreatePS(4, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarLink_PS.shader"));

	Shaders::CreateVS(5, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\GalaxyFog_VS.shader"));
	Shaders::CreatePS(5, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\GalaxyFog_PS.shader"));

	Shaders::CreateVS(6, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Cursor_VS.shader"));
	Shaders::CreatePS(6, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Cursor_PS.shader"));

	Shaders::CreateVS(7, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\AriesNebula_VS.shader"));
	Shaders::CreatePS(7, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\AriesNebula_PS.shader"));
	Shaders::CreateGS(7, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\AriesNebula_GS.shader"));

	Shaders::CreateVS(8, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SpeedParticles_VS.shader"));
	Shaders::CreatePS(8, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SpeedParticles_PS.shader"));

	Shaders::CreateVS(9, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\DotText_VS.shader"));
	Shaders::CreatePS(9, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\DotText_PS.shader"));

	Shaders::CreateVS(10, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PP_VS.shader"));
	Shaders::CreatePS(10, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PP_PS.shader"));

	Shaders::CreateVS(11, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Cross_VS.shader"));
	Shaders::CreatePS(11, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Cross_PS.shader"));

	Shaders::CreateVS(12, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\UiParticle_VS.shader"));
	Shaders::CreatePS(12, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\UiParticle_PS.shader"));

	Shaders::CreateVS(13, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Rect_VS.shader"));
	Shaders::CreatePS(13, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Rect_Strict_PS.shader"));

	Shaders::CreatePS(14, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Rect_Smooth_PS.shader"));

	Shaders::CreateVS(15, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Mesh_VS.shader"));
	Shaders::CreatePS(15, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Mesh_Stretch_PS.shader"));

	Shaders::CreatePS(16, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Mesh_Fit_PS.shader"));

	Shaders::CreateVS(17, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PointCloud_VS.shader"));
	Shaders::CreatePS(17, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PointCloud_PS.shader"));
	Shaders::CreateGS(17, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PointCloud_GS.shader"));

	Shaders::CreateVS(18, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Sphere_VS.shader"));
	Shaders::CreatePS(18, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Sphere_PS.shader"));

	Shaders::CreateVS(19, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarSphere_VS.shader"));
	Shaders::CreatePS(19, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarSphere_PS.shader"));

	Shaders::CreateVS(20, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarCrown_VS.shader"));
	Shaders::CreatePS(20, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarCrown_PS.shader"));

	Shaders::CreateVS(21, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Particle_VS.shader"));
	Shaders::CreatePS(21, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\Particle_Basic_PS.shader"));

	Shaders::CreatePS(22, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SwordBeam_PS.shader"));

	//-----------------------------------------------

	Shaders::CreateVS(23, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\insideNebula.shader"));
	Shaders::CreateVS(24, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\pillarsHand.shader"));
	Shaders::CreateVS(25, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\space.shader"));

	Shaders::CreateVS(26, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\NebulaHeal.shader"));
	Shaders::CreateVS(27, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SkinnedMesh_VS.shader"));
	Shaders::CreateVS(28, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\SkinnedPointCloud_VS.shader"));
	Shaders::CreateVS(29, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\OptimazeNebula.shader"));

	Shaders::CreatePS(23, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\basic.shader"));
	Shaders::CreatePS(24, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\basicLow.shader"));

	Shaders::CreatePS(25, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\UIText_PS.shader"));

	Shaders::CreatePS(26, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\basicBackground.shader"));
	Shaders::CreatePS(27, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\basicLowBackground.shader"));

	Shaders::CreatePS(28, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ui\\Image_Stretch_PS.shader"));

	Shaders::CreatePS(29, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\OptimazeNebulaPS.shader"));

	Shaders::CreateVS(30, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarSphere_Simple_VS.shader"));
	Shaders::CreatePS(30, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarSphere_Simple_PS.shader"));

	Shaders::CreateVS(31, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarClay\\StarClay_VS.shader"));
	Shaders::CreatePS(31, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarClay\\StarClay_PS.shader"));

	Shaders::CreateVS(32, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\vs\\PortalPS.shader"));
	//Shaders::CreatePS(32, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ps\\Portal.shader"));

	//-----------------------------------------------

	Shaders::CreatePS(100, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\ColorCorrection_PS.shader"));

	//-----------------------------------------------

	Shaders::CreatePS(200, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\PerlinNoise.shader"));
	Shaders::CreatePS(201, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\VoronoiNoise.shader"));
	Shaders::CreatePS(202, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\StarNoise.shader"));

	//-----------------------------------------------

	Shaders::CreateCS(0, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\cs\\DepthDown.shader"));
	Shaders::CreateCS(1, nameToPatchLPCWSTR("..\\dx11minimal\\Shaders\\cs\\DepthDraw.shader"));

	//-----------------------------------------------

	ConstBuf::CreateVertexBuffer(15);
	ConstBuf::CreateVertexBuffer(17);
	ConstBuf::CreateVertexBuffer(27);
	ConstBuf::CreateVertexBuffer(28);
}

void Shaders::CleanupCache()
{
	std::string searchPath = "..\\dx11minimal\\Shaders\\cache\\*" + std::string(GetBuildConfig()) + ".cso";

	WIN32_FIND_DATAA findData;
	HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);

	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			std::string filePath = "..\\dx11minimal\\Shaders\\cache\\" + std::string(findData.cFileName);
			DeleteFileA(filePath.c_str());
			Log("Deleted cache file: ");
			Log(findData.cFileName);
			Log("\n");
		} while (FindNextFileA(hFind, &findData));
		FindClose(hFind);
	}
}

void Shaders::vShader(unsigned int n)
{
	currentVS = n;
	if (VS[n].vShader)
	{
		context->VSSetShader(VS[n].vShader, NULL, 0);
	}
	else
	{
		Log("WARNING: Trying to set null vertex shader\n");
	}
}

void Shaders::pShader(unsigned int n)
{
	currentPS = n;
	context->PSSetShader(PS[n].pShader, NULL, 0);
}

void Shaders::gShader(unsigned int n)
{
	currentGS = n;
	context->GSSetShader(GS[n].gShader, NULL, 0);
}

void Shaders::cShader(unsigned int n)
{
	currentCS = n;
	context->CSSetShader(CS[n].cShader, NULL, 0);
}

//////////////////////////////////////////////////////////////////////////////////

void Compute::Dispatch(int csIndex, std::string texInput, std::string texOutput)
{
	int inIndex = Textures::TextureName[texInput];
	int outIndex = Textures::TextureName[texOutput];

	Dispatch(csIndex, inIndex, outIndex);
}

void Compute::Dispatch(int csIndex, int texInput, int texOutput)
{
	Shaders::cShader(csIndex);

	// Input texture
	context->CSSetShaderResources(0, 1, &Textures::Texture[texInput].DepthResView);

	// Out UAV
	Textures::textureDesc outTexture = Textures::Texture[texOutput];
	context->CSSetUnorderedAccessViews(0, 1, &outTexture.UnorderedAccessView, nullptr);

	// Num of thread groups
	uint32_t groupCountX = ((int)outTexture.size.x + 7) / 8;
	uint32_t groupCountY = ((int)outTexture.size.y + 7) / 8;

	context->Dispatch(groupCountX, groupCountY, 1);

	// Disable resources
	ID3D11ShaderResourceView* nullSRV = nullptr;
	ID3D11UnorderedAccessView* nullUAV = nullptr;
	context->CSSetShaderResources(0, 1, &nullSRV);
	context->CSSetUnorderedAccessViews(0, 1, &nullUAV, nullptr);
}

//////////////////////////////////////////////////////////////////////////////////

ID3D11SamplerState* Sampler::pSampler[3][2][2];
ID3D11SamplerState* Sampler::pSamplerComp;

void Sampler::Init()
{
	D3D11_SAMPLER_DESC sampDesc;
	ZeroMemory(&sampDesc, sizeof(sampDesc));

	sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampDesc.MinLOD = 0;
	sampDesc.MaxLOD = D3D11_FLOAT32_MAX;

	D3D11_FILTER filter[] = { D3D11_FILTER_MIN_MAG_MIP_LINEAR,
								D3D11_FILTER_MIN_MAG_MIP_POINT,
								D3D11_FILTER_MIN_POINT_MAG_MIP_LINEAR };

	D3D11_TEXTURE_ADDRESS_MODE address[] = { D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_WRAP };

	constexpr byte fc = sizeof(filter) / sizeof(D3D11_FILTER);
	constexpr byte ac = sizeof(address) / sizeof(D3D11_TEXTURE_ADDRESS_MODE);

	sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;

	for (byte f = 0; f < fc; f++)
	{
		sampDesc.Filter = (D3D11_FILTER)filter[f];

		for (byte u = 0; u < ac; u++)
		{
			for (byte v = 0; v < ac; v++)
			{
				sampDesc.AddressU = address[u];
				sampDesc.AddressV = address[v];
				HRESULT hr = device->CreateSamplerState(&sampDesc, &pSampler[f][u][v]);
			}
		}
	}

	sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	for (int x = 0; x < 4; x++) sampDesc.BorderColor[x] = 0;
	sampDesc.ComparisonFunc = D3D11_COMPARISON_LESS;
	sampDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR;
	device->CreateSamplerState(&sampDesc, &pSamplerComp);

}

void Sampler::Sampler(targetshader shader, unsigned int slot, filter filterType, addr addressU, addr addressV)
{
	if (shader == targetshader::vertex) context->VSSetSamplers(slot, 1, &pSampler[(int)filterType][(int)addressU][(int)addressV]);
	if (shader == targetshader::pixel) context->PSSetSamplers(slot, 1, &pSampler[(int)filterType][(int)addressU][(int)addressV]);
}

void Sampler::SamplerComp(unsigned int slot)
{
	context->PSSetSamplers(slot, 1, &pSamplerComp);
}

//////////////////////////////////////////////////////////////////////////////////

ID3D11Buffer* ConstBuf::buffer[12];

//b0
float ConstBuf::drawerV[constCount];

//b1
float ConstBuf::drawerP[constCount];

//b2
ConstBuf::DrawerMat ConstBuf::drawerMat;

//b3
ConstBuf::Camera ConstBuf::camera;

//b4
ConstBuf::Frame ConstBuf::frame;

//b5
XMFLOAT4 ConstBuf::global[constCount];

//b6
ConstBuf::Factors ConstBuf::factors;

//b7
int ConstBuf::drawerInt[constCount];

//b8
XMMATRIX ConstBuf::drawerMatrix[constCount];

//b9
ConstBuf::ParticlesDesc ConstBuf::particlesInfo;

//b10
XMFLOAT4X4 ConstBuf::drawerFloat4x4[constCount];

//b11
ConstBuf::NebulaDesc ConstBuf::nebulaInfo;


int ConstBuf::roundUp(int n, int r)
{
	return 	n - (n % r) + r;
}

void ConstBuf::Create(ID3D11Buffer*& buf, int size)
{
	D3D11_BUFFER_DESC bd;
	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.ByteWidth = roundUp(size, 16);
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bd.CPUAccessFlags = 0;
	bd.StructureByteStride = 16;

	HRESULT hr = device->CreateBuffer(&bd, NULL, &buf);
}

void ConstBuf::CreateVertexBuffer(int vertexShader)
{
	if (Shaders::VS[vertexShader].pBlob == nullptr)
	{
		OutputDebugStringA("CreateVertexBuffer: pBlob is null, cannot create InputLayout\n");
		return;
	}

	D3D11_INPUT_ELEMENT_DESC layout[5] = {
		{ "POSITION",     0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "NORMAL",       0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD",     0, DXGI_FORMAT_R32G32_FLOAT,       0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_UINT,  0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "BLENDWEIGHT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 48, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	HRESULT hr = device->CreateInputLayout(
		layout, 5,
		Shaders::VS[vertexShader].pBlob->GetBufferPointer(),
		Shaders::VS[vertexShader].pBlob->GetBufferSize(),
		&Shaders::VS[vertexShader].pLayout
	);

	if (FAILED(hr))
	{
		OutputDebugStringA("CreateVertexBuffer: CreateInputLayout failed\n");
		Shaders::VS[vertexShader].pLayout = nullptr;
	}
}

void ConstBuf::Init()
{
	ConstBuf::Create(ConstBuf::buffer[0], sizeof(drawerV));
	ConstBuf::Create(ConstBuf::buffer[1], sizeof(drawerP));
	ConstBuf::Create(ConstBuf::buffer[2], sizeof(drawerMat));
	ConstBuf::Create(ConstBuf::buffer[3], sizeof(camera));
	ConstBuf::Create(ConstBuf::buffer[4], sizeof(frame));
	ConstBuf::Create(ConstBuf::buffer[5], sizeof(global));
	ConstBuf::Create(ConstBuf::buffer[6], sizeof(factors));
	ConstBuf::Create(ConstBuf::buffer[7], sizeof(drawerInt));
	ConstBuf::Create(ConstBuf::buffer[8], sizeof(drawerMatrix));
	ConstBuf::Create(ConstBuf::buffer[9], sizeof(particlesInfo));
	ConstBuf::Create(ConstBuf::buffer[10], sizeof(drawerFloat4x4));
	ConstBuf::Create(ConstBuf::buffer[11], sizeof(nebulaInfo));
}

void ConstBuf::UpdateFrame()
{
	context->UpdateSubresource(ConstBuf::buffer[4], 0, NULL, &frame, 0, 0);
}

void ConstBuf::UpdateDrawerMat()
{
	context->UpdateSubresource(ConstBuf::buffer[2], 0, NULL, &drawerMat, 0, 0);
}

void ConstBuf::UpdateCamera()
{
	context->UpdateSubresource(ConstBuf::buffer[3], 0, NULL, &camera, 0, 0);
}

void ConstBuf::UpdateFactors()
{
	context->UpdateSubresource(ConstBuf::buffer[6], 0, NULL, &factors, 0, 0);
}

void ConstBuf::UpdateParticlesInfo()
{
	context->UpdateSubresource(ConstBuf::buffer[9], 0, NULL, &particlesInfo, 0, 0);
}

void ConstBuf::UpdateNebulaInfo()
{
	context->UpdateSubresource(ConstBuf::buffer[11], 0, NULL, &nebulaInfo, 0, 0);
}

void ConstBuf::ConstToVertex(int i)
{
	context->VSSetConstantBuffers(i, 1, &ConstBuf::buffer[i]);
}

void ConstBuf::ConstToGeometry(int i)
{
	context->GSSetConstantBuffers(i, 1, &ConstBuf::buffer[i]);
}

void ConstBuf::ConstToPixel(int i)
{
	context->PSSetConstantBuffers(i, 1, &ConstBuf::buffer[i]);
}

void ConstBuf::ConstToCompute(int i)
{
	context->CSSetConstantBuffers(i, 1, &ConstBuf::buffer[i]);
}

//////////////////////////////////////////////////////////////////////////////////

ID3D11BlendState* Blend::blendState[3][5];
D3D11_BLEND_DESC Blend::bSDesc;

void Blend::CreateMixStates(int j)
{
	for (int i = 0; i < 5; i++)
	{
		bSDesc.RenderTarget[0].BlendOp = (D3D11_BLEND_OP)(i + 1);
		HRESULT hr = device->CreateBlendState(&bSDesc, &blendState[j][i]);
	}
}

void Blend::Init()
{
	ZeroMemory(&bSDesc, sizeof(D3D11_BLEND_DESC));

	//all additional rt's without alphablend!
	for (int x = 0; x < 8; x++)
	{
		bSDesc.RenderTarget[x].BlendEnable = false;
		bSDesc.RenderTarget[x].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	}

	bSDesc.AlphaToCoverageEnable = false;
	bSDesc.IndependentBlendEnable = true;

	Blend::CreateMixStates(0);

	bSDesc.RenderTarget[0].BlendEnable = TRUE;
	bSDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	bSDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	bSDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	bSDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	bSDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;

	//NO ALPHA
	Blend::CreateMixStates(1);

	//ALPHA
	bSDesc.RenderTarget[0].BlendEnable = TRUE;
	bSDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	bSDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	Blend::CreateMixStates(2);

	float blendFactor[4] = { .0f,.0f,.0f,.0f };
	context->OMSetBlendState(blendState[0][0], blendFactor, 0xffffffff);
}

void Blend::Blending(blendmode mode = blendmode::off, blendop operation = blendop::add)
{
	float blendFactor[4] = { .0f,.0f,.0f,.0f };
	context->OMSetBlendState(blendState[(int)mode][(int)operation], blendFactor, 0xffffffff);
}

//////////////////////////////////////////////////////////////////////////////////

ID3D11DepthStencilState* Depth::pDSState[4];

void Depth::Init()
{
	D3D11_DEPTH_STENCIL_DESC dsDesc;
	// Depth test parameters
	dsDesc.DepthEnable = false;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	dsDesc.DepthFunc = D3D11_COMPARISON_LESS;

	// Stencil test parameters
	dsDesc.StencilEnable = true;
	dsDesc.StencilReadMask = 0xFF;
	dsDesc.StencilWriteMask = 0xFF;

	// Stencil operations if pixel is front-facing
	dsDesc.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_INCR;
	dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

	// Stencil operations if pixel is back-facing
	dsDesc.BackFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.BackFace.StencilDepthFailOp = D3D11_STENCIL_OP_DECR;
	dsDesc.BackFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
	dsDesc.BackFace.StencilFunc = D3D11_COMPARISON_ALWAYS;

	// Create depth stencil state
	dsDesc.StencilEnable = false;

	dsDesc.DepthEnable = false;
	device->CreateDepthStencilState(&dsDesc, &pDSState[0]);//off

	dsDesc.DepthEnable = true;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	device->CreateDepthStencilState(&dsDesc, &pDSState[1]);//read & write

	dsDesc.DepthEnable = true;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	device->CreateDepthStencilState(&dsDesc, &pDSState[2]);//read

	dsDesc.DepthEnable = false;
	dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	device->CreateDepthStencilState(&dsDesc, &pDSState[3]);//write
}

void Depth::Depth(depthmode mode)
{
	context->OMSetDepthStencilState(pDSState[(int)mode], 1);
}

//////////////////////////////////////////////////////////////////////////////////

ID2D1Factory* d2dFactory = nullptr;
ID2D1HwndRenderTarget* d2dRenderTarget = nullptr;

void InitD2D(HWND hwnd)
{
	// ??? 1: ???????? ???????
	D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2dFactory);

	// ??? 2: ???????? ??????? ????
	RECT rc;
	GetClientRect(hwnd, &rc);

	// ??? 3: ???????? ??????-???????
	D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties();
	D2D1_HWND_RENDER_TARGET_PROPERTIES hwndProps =
		D2D1::HwndRenderTargetProperties(hwnd,
			D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top));

	// ??? 4: ??????? render target
	d2dFactory->CreateHwndRenderTarget(rtProps, hwndProps, &d2dRenderTarget);
}

//////////////////////////////////////////////////////////////////////////////////

D3D_DRIVER_TYPE	Device::driverType = D3D_DRIVER_TYPE_NULL;

void Device::Init(HWND hwnd, int width, int height)
{
	HRESULT hr;

	DXGI_SWAP_CHAIN_DESC sd;
	ZeroMemory(&sd, sizeof(sd));
	sd.BufferCount = 2;
	sd.BufferDesc.Width = width;
	sd.BufferDesc.Height = height;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = FRAMES_PER_SECOND;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	sd.OutputWindow = hwnd;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.Windowed = true;

	hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, DirectXDebugMode ? D3D11_CREATE_DEVICE_DEBUG : 0, 0, 0, D3D11_SDK_VERSION, &sd, &swapChain, &device, NULL, &context);

	Textures::Texture[mainRTIndex].pTexture = NULL;
	hr = swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&Textures::Texture[mainRTIndex].pTexture);

	hr = device->CreateRenderTargetView(Textures::Texture[mainRTIndex].pTexture, NULL, &Textures::Texture[mainRTIndex].RenderTargetView[0][0]);

	Textures::Texture[mainRTIndex].pTexture->Release();
	Textures::Texture[mainRTIndex].pTexture = nullptr;
}

//////////////////////////////////////////////////////////////////////////////////

void InputAssembler::IA(topology topoType)
{
	D3D11_PRIMITIVE_TOPOLOGY ttype = D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
	switch (topoType)
	{
	case topology::triList:
		ttype = D3D_PRIMITIVE_TOPOLOGY::D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
		break;
	case topology::lineList:
		ttype = D3D_PRIMITIVE_TOPOLOGY::D3D10_PRIMITIVE_TOPOLOGY_LINELIST;
		break;
	case topology::lineStrip:
		ttype = D3D_PRIMITIVE_TOPOLOGY::D3D10_PRIMITIVE_TOPOLOGY_LINESTRIP;
		break;
	case topology::pointList:
		ttype = D3D_PRIMITIVE_TOPOLOGY::D3D10_PRIMITIVE_TOPOLOGY_POINTLIST;
		break;
	}

	context->IASetPrimitiveTopology(ttype);
	context->IASetInputLayout(Shaders::VS[Shaders::currentVS].pLayout);
}

void InputAssembler::vBuffer(int i)
{
	unsigned int stride = sizeof(Models::VertexType);
	unsigned int offset = 0;

	// Set the vertex buffer to active in the input assembler so it can be rendered.
	context->IASetVertexBuffers(0, 1, &Models::Model[i].vertexBuffer, &stride, &offset);
	context->IASetIndexBuffer(Models::Model[i].indexBuffer, DXGI_FORMAT_R32_UINT, 0);
}

void InputAssembler::vBufferNull()
{
	context->IASetInputLayout(NULL);
	context->IASetVertexBuffers(0, 0, NULL, NULL, NULL);
}

//////////////////////////////////////////////////////////////////////////////////

void Dx11Init(HWND hwnd, int width, int height)
{
	Audio::Init();
	Device::Init(hwnd, width, height);
	Rasterizer::Init(width, height);
	Depth::Init();
	Blend::Init();
	ConstBuf::Init();
	Sampler::Init();
	Shaders::Init();
	Models::Init();

	// main RT
	Textures::Create(mainRTIndex, Textures::tType::flat, Textures::tFormat::u8, XMFLOAT2(width, height), false, true);
	// rt1
	Textures::Create(1, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width, height), true, true);
	// rt2
	Textures::Create(2, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width, height), true, true);

	// 1/2 sized uav
	Textures::Create(3, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 2, height / 2), false, false, true);
	// 1/2 sized rt
	Textures::Create(4, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 2, height / 2), true, true);

	// 1/4 sized uav
	Textures::Create(5, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 4, height / 4), false, false, true);
	// 1/4 sized rt
	Textures::Create(6, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 4, height / 4), true, true);

	// 1/8 sized uav
	Textures::Create(7, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 8, height / 8), false, false, true);
	// 1/8 sized rt
	Textures::Create(8, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 8, height / 8), true, true);

	// 1/16 sized uav
	Textures::Create(9, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 16, height / 16), false, false, true);
	// 1/16 sized rt
	Textures::Create(10, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 16, height / 16), true, true);

	// full sized uav
	Textures::Create(11, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width, height), false, false, true);
	// full sized rt
	Textures::Create(12, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width, height), true, true);

	// perlin noise rt
	Textures::Create("PerlinNoise", Textures::tType::flat, Textures::tFormat::r8, XMFLOAT2(256, 256), true, false);
	// voronoi noise rt
	Textures::Create("VoronoiNoise", Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(1024, 1024), true, false);
	// star noise rt
	Textures::Create("StarNoise", Textures::tType::flat, Textures::tFormat::r8, XMFLOAT2(256, 256), true, false);

	// space background rt
	Textures::Create("SpaceBackground", Textures::tType::flat, Textures::tFormat::u8, XMFLOAT2(width, height), true, false);
}

void Dx11Resize(int width, int height)
{
	if (!swapChain || !device || !context || width <= 0 || height <= 0)
		return;

	// 1. Отвязываем все текущие таргеты и ресурсы
	context->OMSetRenderTargets(0, nullptr, nullptr);
	Textures::UnbindAll();

	// 2. Освобождаем mainRT и все экранные буферы (1..12 + SpaceBackground)
	Textures::ReleaseTexture(mainRTIndex);
	for (int i = 1; i <= 12; i++)
	{
		Textures::ReleaseTexture(i);
	}
	int bgIndex = Textures::TextureName["SpaceBackground"];
	Textures::ReleaseTexture(bgIndex);

	context->Flush();

	// 3. Меняем размер буферов SwapChain
	HRESULT hr = swapChain->ResizeBuffers(0, (UINT)width, (UINT)height, DXGI_FORMAT_UNKNOWN, 0);
	if (FAILED(hr))
		return;

	// 4. Заново получаем BackBuffer для mainRTIndex
	ID3D11Texture2D* backBuffer = nullptr;
	swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);
	device->CreateRenderTargetView(backBuffer, NULL, &Textures::Texture[mainRTIndex].RenderTargetView[0][0]);
	backBuffer->Release();

	// Обновляем параметры mainRT (включая новый DepthStencilView)
	Textures::ProcessCreating(mainRTIndex, Textures::tType::flat, Textures::tFormat::u8, XMFLOAT2((float)width, (float)height), false, true, false);

	// 5. Пересоздаем зависимые от разрешения рендер-таргеты
	Textures::ProcessCreating(1, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2((float)width, (float)height), true, true, false);
	Textures::ProcessCreating(2, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2((float)width, (float)height), true, true, false);

	Textures::ProcessCreating(3, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 2.0f, height / 2.0f), false, false, true);
	Textures::ProcessCreating(4, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 2.0f, height / 2.0f), true, true, false);

	Textures::ProcessCreating(5, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 4.0f, height / 4.0f), false, false, true);
	Textures::ProcessCreating(6, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 4.0f, height / 4.0f), true, true, false);

	Textures::ProcessCreating(7, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 8.0f, height / 8.0f), false, false, true);
	Textures::ProcessCreating(8, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 8.0f, height / 8.0f), true, true, false);

	Textures::ProcessCreating(9, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 16.0f, height / 16.0f), false, false, true);
	Textures::ProcessCreating(10, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2(width / 16.0f, height / 16.0f), true, true, false);

	Textures::ProcessCreating(11, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2((float)width, (float)height), false, false, true);
	Textures::ProcessCreating(12, Textures::tType::flat, Textures::tFormat::s16, XMFLOAT2((float)width, (float)height), true, true, false);

	Textures::ProcessCreating(bgIndex, Textures::tType::flat, Textures::tFormat::u8, XMFLOAT2((float)width, (float)height), true, false, false);

	// 6. Обновляем Viewport и Scissors
	Textures::RenderTarget(mainRTIndex, 0);
}

//////////////////////////////////////////////////////////////////////////////////

void Draw::Clear(color4 color)
{
	context->ClearRenderTargetView(Textures::Texture[Textures::currentRT].RenderTargetView[0][0], XMVECTORF32{ color.r,color.g,color.b,color.a });
}

void Draw::ClearDepth()
{
	context->ClearDepthStencilView(Textures::Texture[Textures::currentRT].DepthStencilView[0], D3D11_CLEAR_DEPTH, 1.0f, 0);
}

void Draw::NullDrawer(int quadCount, unsigned int instances = 1)
{
	ConstBuf::Update(0, ConstBuf::drawerV);
	ConstBuf::ConstToVertex(0);
	ConstBuf::Update(1, ConstBuf::drawerP);
	ConstBuf::ConstToPixel(1);

	context->DrawInstanced(quadCount * 6, instances, 0, 0);
}

void Draw::Drawer(int quadCount)
{
	ConstBuf::Update(0, ConstBuf::drawerV);
	ConstBuf::ConstToVertex(0);
	ConstBuf::Update(1, ConstBuf::drawerP);
	ConstBuf::ConstToPixel(1);

	context->Draw(quadCount * 6, 0);
}

void Draw::SwitchRenderTextures() {
	int index = 3 - Textures::currentRT;
	Textures::RenderTarget(index, 0);
	context->PSSetShaderResources(0, 1, &Textures::Texture[3 - index].TextureResView);
}

void Draw::OutputRenderTextures() {
	int index = Textures::currentRT;
	Textures::RenderTarget(mainRTIndex, 0);
	context->PSSetShaderResources(0, 1, &Textures::Texture[index].TextureResView);
}

void Draw::Present()
{
	Textures::UnbindAll();
	swapChain->Present(1, 0);
}


