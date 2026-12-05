#include <string>
#include <cstdlib>
static std::string Appeal_Default_Resources() { const char *p=std::getenv("APPEAL_RESOURCE_FOLDER");return p&&*p?p:"./Resources"; }

#ifdef __MINGW32__
	///Windows
	#include "SDL2/SDL.h"
	#include "SDL2/SDL_mixer.h"
#endif

#ifdef __linux__
    /// linux
	#include <SDL2/SDL.h>
	#include <SDL2/SDL_mixer.h>
#endif

#include <algorithm>
#include <atomic>
#include <mutex>
#include <map>
#include <memory>
#include <array>
#include <fstream>
#include <sstream>
#include <string>
#include "Music.h"
#include "SFX.h"
#include "Named_List.h"
#include "File_IO.h"
#include <cstdlib>



std::string Resources, Music_Path, SFX_Path, Playlist_Path;


int Frequency, Chanels, Chunksize;
bool Music_On, SFX_On;
bool Auto_Play = false;
bool Track_Was_Playing = false;
bool DEBUG = false;
bool Audio_Ready = false;
int Music_Volume = MIX_MAX_VOLUME;

// PCM streams are mixed by SDL_mixer; only this small mutex is taken by its callback.
struct Video_Sound {
    SDL_AudioStream *Stream=nullptr;bool Paused=false;uint64_t Consumed=0;
    ~Video_Sound(){if(Stream)SDL_FreeAudioStream(Stream);}
};
std::mutex Video_Sound_Mutex;
std::map<std::string,std::unique_ptr<Video_Sound>> Video_Sounds;
std::atomic<int> Video_Sound_Gain{MIX_MAX_VOLUME};
std::atomic<bool> Video_Sound_Muted{false};
void Mix_Video(void*,Uint8 *Output,int Length)
{
    std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);
    std::array<Uint8,8192> Buffer{};
    for(auto &Item:Video_Sounds) {
        auto &Sound=*Item.second;if(Sound.Paused)continue;
        for(int Offset=0;Offset<Length;) {
            const int Bytes=SDL_AudioStreamGet(Sound.Stream,Buffer.data(),std::min(int(Buffer.size()),Length-Offset));
            if(Bytes<=0)break;
            Sound.Consumed+=Bytes/4;
            SDL_MixAudioFormat(Output+Offset,Buffer.data(),AUDIO_S16SYS,Bytes,Video_Sound_Muted?0:Video_Sound_Gain.load());
            Offset+=Bytes;
        }
    }
}
void Clear_Video_Sounds(){std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);Video_Sounds.clear();}

// Serialize script commands with the playback monitor. Commands also call each other.
std::recursive_mutex Audio_Mutex;
std::atomic<bool> Stop_Monitor{false};
SDL_Thread *Playback_Monitor = nullptr;

extern "C" void Update();

int Monitor_Playback(void *)
{
	while(!Stop_Monitor.load())
	{
		Update();
		SDL_Delay(10);
	}
	return 0;
}

Named_List<Music> Sound_Track;
Named_List<SFX> SFX_List;

std::string Trim(std::string Text)
{
	const std::string Whitespace = " \t\r\n";
	size_t Start = Text.find_first_not_of(Whitespace);
	if(Start == std::string::npos) return "";

	size_t End = Text.find_last_not_of(Whitespace);
	return Text.substr(Start, End - Start + 1);
}

std::string Song_Name_From_File(std::string File)
{
	size_t Slash = File.find_last_of("/\\");
	if(Slash != std::string::npos)
	{
		File = File.substr(Slash + 1);
	}

	size_t Dot = File.find_last_of('.');
	if(Dot != std::string::npos)
	{
		File = File.substr(0, Dot);
	}

	return File;
}

bool Read_Playlist_Line(std::string Line, std::string &Name, std::string &File_Name)
{
	Line = Trim(Line);
	if(Line == "" || Line[0] == '#' || Line[0] == '/') return false;

	if(Line[0] == '"')
	{
		size_t End_Quote = Line.find('"', 1);
		if(End_Quote != std::string::npos)
		{
			Name = Line.substr(1, End_Quote - 1);
			File_Name = Trim(Line.substr(End_Quote + 1));
			return File_Name != "";
		}
	}

	std::istringstream Stream(Line);
	std::string First, Second;
	Stream >> First;
	Stream >> Second;

	if(First == "") return false;

	if(Second == "")
	{
		File_Name = First;
		Name = Song_Name_From_File(First);
	}
	else
	{
		Name = First;
		File_Name = Second;
	}

	return true;
}

bool Ensure_Audio()
{
	if(Audio_Ready)
	{
		return true;
	}

	if(SDL_WasInit(SDL_INIT_AUDIO) == 0 && SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
	{
		printf("SDL_Audio could not initialize! SDL_Error: %s\n", SDL_GetError());
		return false;
	}

	if(Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0)
	{
		printf("SDL_mixer could not open audio! Mix_Error: %s\n", Mix_GetError());
		return false;
	}

	Audio_Ready = true;
    Mix_SetPostMix(Mix_Video,nullptr);
	Mix_VolumeMusic(Music_Volume);
	if(DEBUG)
	{
		std::cout << "SDL audio driver: " << SDL_GetCurrentAudioDriver() << std::endl;
	}
	return true;
}

extern "C" void Set_Playlist_Path(std::string Path)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Playlist_Path = Path;
	if(!Playlist_Path.empty() && Playlist_Path.back() != '/' && Playlist_Path.back() != '\\')
	{
		Playlist_Path += '/';
	}
}

extern "C" void Set_Paths(std::string Path_of_Resources)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Resources = Path_of_Resources;
	Music_Path = Resources + "/Audio/Music/";
    SFX_Path =  Resources + "/Audio/SFX/";
	Set_Playlist_Path(Resources + "/Audio/Playlist");
}

extern "C" void Constructor()
{
	Set_Paths((Appeal_Default_Resources()+""));
	Frequency = 22050;
    Chanels = 2;
    Chunksize = 4096;   
    Music_On = true;
    SFX_On = true;

	// Initialize SDL audio, but leave the audio device closed until playback.
	if(SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
	{
		printf( "SDL_Audio could not initialize! SDL_Error: %s\n", SDL_GetError() );
	}
	Stop_Monitor = false;
	Playback_Monitor = SDL_CreateThread(Monitor_Playback, "Appeal Audio", nullptr);
	if(Playback_Monitor == nullptr)
	{
		std::cerr << "Audio playback monitor could not start: " << SDL_GetError() << std::endl;
	}
}


extern "C" void Destructor()
{
	// Join before taking the state lock or closing SDL, so the worker cannot deadlock
	// with shutdown or execute code after this plugin is unloaded.
	Stop_Monitor = true;
	if(Playback_Monitor != nullptr)
	{
		SDL_WaitThread(Playback_Monitor, nullptr);
		Playback_Monitor = nullptr;
	}
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
    if(Audio_Ready) { Mix_HaltMusic(); Mix_HaltChannel(-1); }
    if(Audio_Ready) Mix_SetPostMix(nullptr,nullptr);
    Clear_Video_Sounds();
    Sound_Track.Clear();
    SFX_List.Clear();
	if(Audio_Ready)
	{
		Mix_HaltMusic();
		Mix_HaltChannel(-1);
		Mix_CloseAudio();
		Audio_Ready = false;
	}

	if(SDL_WasInit(SDL_INIT_AUDIO) != 0)
	{
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
	}
}

extern "C" void Debug(bool Enable)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	DEBUG = Enable;
}

extern "C" void Play()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Music_On = true;
	if(Music_On && Ensure_Audio())
	{
		if(Sound_Track.Nodes > 0)
		{
			if(Sound_Track.Current->Value.Play() && DEBUG)
			{
				std::cout << "Playing: " << Sound_Track.Current->Name << std::endl;
			}
			Track_Was_Playing = Mix_PlayingMusic() != 0;
		}
		else std::cout << "The playlist is empty" << std::endl;
	}
}

extern "C" void Play_Track(int Track)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Sound_Track.Go_To(Track);
	Play();
}

extern "C" void Play_Song(std::string Name)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Sound_Track.Find(Name))
	{
		Play();
	}
	else
	{
		std::cout << "Song not found: " << Name << std::endl;
	}
}


extern "C" void Load_Song(std::string Name, std::string Music_File)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(!Ensure_Audio()) return;

	Sound_Track.Add_Node();
	Sound_Track.Current->Name = Music_File;
	Sound_Track.Current->Value.Load(Music_File);
	Sound_Track.Current->Name = Name;
}

extern "C" void Stop()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Music_On = false;
	Track_Was_Playing = false;
	if(Sound_Track.Nodes > 0)
	{
		Sound_Track.Current->Value.Stop();
	}
	if(Audio_Ready)
	{
		Mix_HaltMusic();
		Mix_HaltChannel(-1);
		Mix_CloseAudio();
		Audio_Ready = false;
	}
}

extern "C" void Next()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Sound_Track.Next();
	Play();
}

extern "C" void Back()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Sound_Track.Back();
	Play();
}

extern "C" void Clear_Play_List()
{
    std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
    if(Audio_Ready) Mix_HaltMusic();
    Music_On = false;
    Track_Was_Playing = false;
    Sound_Track.Clear();
}

extern "C" void Load_Play_List(std::string Play_List)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Play_List = Playlist_Path + Play_List;
	std::string Name, File_Name;
	std::ifstream File(Play_List.c_str());

	if(!File.is_open())
	{
		std::cout << "Playlist did not open: " << Play_List << std::endl;
		return;
	}

	std::string Line;
	while(std::getline(File, Line))
	{
		if(Read_Playlist_Line(Line, Name, File_Name))
		{
			Load_Song(Name, File_Name);
		}
	}

	if(Sound_Track.Nodes > 0)
	{
		Sound_Track.Go_To(1);
	}
}

extern "C" void Load_SFX(std::string Name, std::string SFX_File)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(!Ensure_Audio()) return;

	SFX_List.Add_Node();
	SFX_List.Current->Value.Load(SFX_File);
	SFX_List.Current->Name = Name;
}

extern "C" void Play_SFX()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(SFX_On && SFX_List.Nodes > 0 && Ensure_Audio()) SFX_List.Current->Value.Play();
}

extern "C" void Play_SFX_Name(std::string Name)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(SFX_List.Find(Name)) Play_SFX();
}

extern "C" void Mute()
{
    Video_Sound_Muted=true;
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	SFX_On = false;
	Stop();
}

extern "C" void UnMute()
{
    Video_Sound_Muted=false;
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	SFX_On = true;
	Music_On = true;
	if(Sound_Track.Nodes>0) Play();
}

extern "C" void Set_Volume(int Volume)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Volume < 0) Volume = 0;
	if(Volume > 128) Volume = 128;
	Music_Volume = Volume;
    Video_Sound_Gain=Volume;
	if(Audio_Ready)
	{
		Mix_VolumeMusic(Music_Volume);
	}
}

extern "C" int Get_Volume()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	return Music_Volume;
}

extern "C" void Set_Volume_Percent(int Percent)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Percent < 0) Percent = 0;
	if(Percent > 100) Percent = 100;
	Set_Volume((Percent * MIX_MAX_VOLUME + 50) / 100);
}

extern "C" int Get_Volume_Percent()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	return (Music_Volume * 100 + (MIX_MAX_VOLUME / 2)) / MIX_MAX_VOLUME;
}

extern "C" void Set_Current_Loop(int Loop)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Sound_Track.Nodes > 0)
	{
		Sound_Track.Current->Value.Loop = Loop != 0;
		if(Music_On && Audio_Ready && Mix_PlayingMusic())
		{
			Play();
		}
	}
}

extern "C" bool Current_Looping()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Sound_Track.Nodes > 0)
	{
		return Sound_Track.Current->Value.Loop;
	}
	return false;
}

extern "C" void Auto_Play_Next(int Auto_Play_On)
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	Auto_Play = Auto_Play_On != 0;
}

extern "C" bool Auto_Play_Next_Status()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	return Auto_Play;
}

extern "C" void Update()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(!Auto_Play || !Music_On || !Audio_Ready || Sound_Track.Nodes < 1)
	{
		if(Audio_Ready)
		{
			Track_Was_Playing = Mix_PlayingMusic() != 0;
		}
		return;
	}

	bool Playing = Mix_PlayingMusic() != 0;
	if(Track_Was_Playing && !Playing)
	{
		Sound_Track.Next();
		Play();
		return;
	}

	Track_Was_Playing = Playing;
}

extern "C" std::string Current_Song()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	if(Sound_Track.Nodes > 0)
	{
		return Sound_Track.Current->Name;
	}
	return "";
}

extern "C" bool Is_Muted()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	return !Music_On;
}

extern "C" bool Is_Playing()
{
	std::lock_guard<std::recursive_mutex> Lock(Audio_Mutex);
	return Audio_Ready && Mix_PlayingMusic() != 0;
}

extern "C" bool Queue_Video(const char *Name,const int16_t *Samples,int Frames,int Rate,int Channels)
{
    if(!Name || !Samples || Frames<=0 || Frames>480000 || Rate!=48000 || Channels!=2)return false;
    std::lock_guard<std::recursive_mutex> Audio_Lock(Audio_Mutex);
    if(!Ensure_Audio())return false;
    std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);
    auto &Sound=Video_Sounds[Name];
    if(!Sound) {
        Sound=std::make_unique<Video_Sound>();
        Sound->Stream=SDL_NewAudioStream(AUDIO_S16SYS,2,48000,AUDIO_S16SYS,2,44100);
        if(!Sound->Stream){Video_Sounds.erase(Name);return false;}
    }
    if(SDL_AudioStreamAvailable(Sound->Stream)>44100*4)return false;
    return SDL_AudioStreamPut(Sound->Stream,Samples,Frames*4)==0;
}
extern "C" void Pause_Video(const char *Name,bool Paused)
{
    if(!Name)return;
    std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);
    auto It=Video_Sounds.find(Name);if(It!=Video_Sounds.end())It->second->Paused=Paused;
}
extern "C" void Flush_Video(const char *Name)
{
    if(!Name)return;
    std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);Video_Sounds.erase(Name);
}
extern "C" uint64_t Video_Audio_Frames(const char *Name)
{
    if(!Name)return 0;
    std::lock_guard<std::mutex> Lock(Video_Sound_Mutex);
    auto It=Video_Sounds.find(Name);return It==Video_Sounds.end()?0:It->second->Consumed;
}
