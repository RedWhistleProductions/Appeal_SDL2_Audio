/**********************************
* Appeal                          *
* Copyright (C) Billy Snyder 2024 *
**********************************/

#pragma once
#include <filesystem>

#ifdef __MINGW32__
	///Windows
	#include "SDL2/SDL_mixer.h"
#endif

#ifdef __linux__
    /// linux
	#include "SDL2/SDL_mixer.h"
#endif

#ifdef __APPLE__
    /// OSX
#endif

#include <string>
#include <utility>
#include <iostream>

extern std::string Resources;
extern std::string SFX_Path;

class SFX
{

public:
    Mix_Chunk *Effect;
    int Channel;
    std::string Name;
    SFX();
    ~SFX() { if(Effect) Mix_FreeChunk(Effect); }
    SFX(const SFX&) = delete;
    SFX &operator=(const SFX&) = delete;
    SFX(SFX &&Other) noexcept : Effect(std::exchange(Other.Effect, nullptr)), Channel(Other.Channel), Name(std::move(Other.Name)) {}
    SFX &operator=(SFX &&Other) noexcept {
        if(this != &Other) { if(Effect) Mix_FreeChunk(Effect); Effect = std::exchange(Other.Effect, nullptr); Channel = Other.Channel; Name = std::move(Other.Name); }
        return *this;
    }
    void Load(std::string name);
    void Play();
    void Play(int);
    void SetChannel(int);
};

SFX::SFX()
{
    Effect = NULL;
    Channel = -1;
}


void SFX::Load(std::string File)
{
    Name = File;
    if(!std::filesystem::path(File).is_absolute()) {
        auto local=std::filesystem::path(Resources)/File;
        File=std::filesystem::exists(local)?local.generic_string():SFX_Path+Name;
    }
    if(Effect != NULL)Mix_FreeChunk(Effect);
    Effect = Mix_LoadWAV(File.c_str() );
    /*
        Set Channel to -1 sets Channel to what ever Channel is available
        then store that Channel by using Channel = Mix_PlayChannel( Channel, Effect, 0 );
    */
    Channel =  -1;

    //For Debugging
    if(Effect == NULL){
        std::cout << "File did not load" << std::endl
            << "Path = " << File << std::endl;
    }
}

void SFX::Play()
{
    if(Effect == NULL)
    {
        std::cout << "Sound effect did not play" << std::endl
                  << "Effect = " << Name << std::endl
                  << "Mix_Error = " << Mix_GetError() << std::endl;
        return;
    }

    Channel = Mix_PlayChannel( Channel, Effect, 0 );
    if(Channel < 0)
    {
        std::cout << "Sound effect did not play" << std::endl
                  << "Effect = " << Name << std::endl
                  << "Mix_Error = " << Mix_GetError() << std::endl;
    }
}

void SFX::SetChannel(int X)
{
    Channel = X;
}

void SFX::Play(int X)
{
    if(Effect == NULL)
    {
        std::cout << "Sound effect did not play" << std::endl
                  << "Effect = " << Name << std::endl
                  << "Mix_Error = " << Mix_GetError() << std::endl;
        return;
    }

    Channel = Mix_PlayChannel( Channel, Effect, X );
    if(Channel < 0)
    {
        std::cout << "Sound effect did not play" << std::endl
                  << "Effect = " << Name << std::endl
                  << "Mix_Error = " << Mix_GetError() << std::endl;
    }
}



