// PocketOS Labs - WebAudio transport for the engine's supplied WAD sounds.
// SPDX-License-Identifier: GPL-2.0-or-later

#include <emscripten.h>
#include <stdio.h>
#include <stdint.h>
#include "doomtype.h"
#include "i_sound.h"
#include "w_wad.h"
#include "z_zone.h"
#include "m_config.h"

int snd_samplerate = 44100;
int snd_cachesize = 16 * 1024 * 1024;
int snd_maxslicetime_ms = 28;
int snd_sfxdevice = SNDDEVICE_SB, snd_musicdevice = SNDDEVICE_SB;
char* snd_musiccmd = "";

static int prefix = 1;

EM_JS( int, audio_start, (int channel, int lump, const void* data, int length, int volume, int sep), {
    return Module.labAudio.effect(channel, lump, HEAPU8.subarray(data, data + length), volume, sep) ? channel : -1;
});
EM_JS( void, audio_stop, (int channel), { Module.labAudio.stopEffect(channel); });
EM_JS( int, audio_playing, (int channel), { return Module.labAudio.effectPlaying(channel) ? 1 : 0; });
EM_JS( void, audio_params, (int channel, int volume, int sep), { Module.labAudio.effectParams(channel, volume, sep); });
EM_JS( void, music_register, (const void* data, int length), {
    Module.labAudio.registerSong(HEAPU8.slice(data, data + length));
});
EM_JS( void, music_start, (int looping), { Module.labAudio.playSong(!!looping); });
EM_JS( void, music_stop, (), { Module.labAudio.stopSong(); });
EM_JS( int, music_playing, (), { return Module.labAudio.musicPlaying() ? 1 : 0; });
EM_JS( void, music_volume, (int volume), { Module.labAudio.musicVolume(volume); });
EM_JS( void, music_pause, (), { Module.labAudio.pauseSong(); });
EM_JS( void, music_resume, (), { Module.labAudio.resumeSong(); });

void I_InitSound( boolean use_sfx_prefix ) { prefix = use_sfx_prefix; }
void I_ShutdownSound( void ) { for ( int i = 0; i < 32; ++i ) audio_stop( i ); music_stop(); }
void I_UpdateSound( void ) {}
void I_PrecacheSounds( sfxinfo_t* s, int n ) { (void)s; (void)n; }

int I_GetSfxLumpNum( sfxinfo_t* sfx ) {
    char name[16];
    if ( sfx->link ) sfx = sfx->link;
    snprintf( name, sizeof( name ), "%s%.8s", prefix ? "DS" : "", sfx->name );
    return W_CheckNumForName( name );
}

int I_StartSound( sfxinfo_t* sfx, int channel, int volume, int sep ) {
    int lump = sfx->lumpnum;
    if ( lump < 0 || channel < 0 || channel >= 32 ) return -1;

    const int size = W_LumpLength( (unsigned)lump );
    if ( size < 8 || size > 2000000 ) return -1;
    const void* data = W_CacheLumpNum( lump, PU_STATIC );
    int result = audio_start( channel, lump, data, size, volume, sep );
    W_ReleaseLumpNum( lump );
    return result;
}

void I_UpdateSoundParams( int channel, int volume, int sep ) {
    if ( channel >= 0 ) audio_params( channel, volume, sep );
}
void I_StopSound( int channel ) { if ( channel >= 0 ) audio_stop( channel ); }
boolean I_SoundIsPlaying( int channel ) { return channel >= 0 && audio_playing( channel ); }

void I_InitMusic( void ) {}
void I_ShutdownMusic( void ) { music_stop(); }
void I_SetMusicVolume( int volume ) { music_volume( volume ); }
void I_PauseSong( void ) { music_pause(); }
void I_ResumeSong( void ) { music_resume(); }
void* I_RegisterSong( void* data, int length ) {
    if ( data && length > 0 && length <= 2000000 ) {
        music_register( data, length );
        return data;
    }
    return NULL;
}
void I_UnRegisterSong( void* handle ) { (void)handle; music_stop(); }
void I_PlaySong( void* handle, boolean looping ) { if ( handle ) music_start( looping ); }
void I_StopSong( void ) { music_stop(); }
boolean I_MusicIsPlaying( void ) { return music_playing(); }

void I_BindSoundVariables( void ) {
    M_BindVariable( "snd_samplerate", &snd_samplerate );
    M_BindVariable( "snd_cachesize", &snd_cachesize );
    M_BindVariable( "snd_maxslicetime_ms", &snd_maxslicetime_ms );
    M_BindVariable( "snd_sfxdevice", &snd_sfxdevice );
    M_BindVariable( "snd_musicdevice", &snd_musicdevice );
    M_BindVariable( "snd_musiccmd", &snd_musiccmd );
}
