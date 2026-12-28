#include "assetRegister.h"
#include "../../Engine/dx11.h"


std::unordered_map<std::string, const assetRegister::AssetDict*> assetRegister::assetMap;


void assetRegister::InitAssetRegister()
{
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    assetMap["soundName"] = &Audio::SoundName;
    assetMap["textureName"] = &Textures::TextureName;
}