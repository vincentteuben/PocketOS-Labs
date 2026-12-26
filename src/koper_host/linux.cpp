//
//  PocketOS Labs - RIZZISTA - Linux program
//
//     koper FOLDER              look at the schematics in a folder
//     koper FILE                look at one schematic
//     koper FILE --shot X.ppm   draw without a window, for tests
//
//  Save writes back to the same files.
//
//  More options: --size 1280x720, and for a shot --do "tap 100 200; drag 1 2 3 4;
//  pinch 1.5 600 300; wait 500; type 22k; enter".
//

// Includes
#include "host.h"
#include "../apps/koper/koper.h"
#include "../apps/koper/studio.h"
#include "pocketos/platform.h"

#include <SDL.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace {

int width = 1280;
int height = 720;
uint32_t test_clock = 0;

// Where each file came from, and what was in it.
struct Source {
    fs::path path;
    std::string content;
};

std::map<std::string, Source> sources;
fs::path folder = ".";

std::string read( const fs::path& path ) {
    std::ifstream in( path, std::ios::binary );
    return std::string( std::istreambuf_iterator<char>( in ), {} );
}

void add( const fs::path& path ) {
    if ( path.extension() != ".kicad_sch" && path.extension() != ".kicad_pcb" && path.extension() != ".kicad_pro" ) return;
    const auto name = path.filename().string();
    sources[name] = { path, read( path ) };
    koper_host::add_file( name, sources[name].content );
}

// The swap below would also replace a protected file, so ask first. The mode
// counts too, because everything is writable for an administrator.
bool writable( const fs::path& path ) {
    std::error_code error;
    const auto mode = fs::status( path, error ).permissions();
    return !error && ( mode & fs::perms::owner_write ) != fs::perms::none && access( path.c_str(), W_OK ) == 0;
}

// Writes all files beside the old ones first, and only then puts them in their
// place. A full disk therefore never damages a schematic.
void save_changes() {
    std::vector<pocketos::koper::ProjectFile> files;
    if ( !koper_host::take_save( files ) ) return;

    struct Job {
        std::string name;
        fs::path target, fresh;
    };
    std::vector<Job> jobs;
    std::error_code error;
    std::string problem;

    for ( const auto& file : files ) {
        const auto known = sources.find( file.name );
        fs::path target = known != sources.end() ? fs::canonical( known->second.path, error ) : folder / file.name;
        if ( known != sources.end() && ( error || read( target ) != known->second.content ) )
            problem = file.name + " was changed by another program";
        else if ( known != sources.end() && !writable( target ) ) problem = file.name + " is protected against changes";
        else if ( known == sources.end() && fs::exists( target, error ) ) problem = file.name + " exists already";
        if ( !problem.empty() ) break;

        auto fresh = target;
        fresh += ".koper-new";
        jobs.push_back( { file.name, target, fresh } );
        std::ofstream out( fresh, std::ios::binary | std::ios::trunc );
        out.write( file.content.data(), std::streamsize( file.content.size() ) );
        out.close();
        if ( !out || read( fresh ) != file.content ) problem = "Cannot write in " + target.parent_path().string();
        else if ( known != sources.end() ) fs::permissions( fresh, fs::status( target, error ).permissions(), error );
        if ( !problem.empty() ) break;
    }

    for ( size_t i = 0; i < jobs.size() && problem.empty(); ++i ) {
        fs::rename( jobs[i].fresh, jobs[i].target, error );
        if ( error ) {
            problem = "Cannot replace " + jobs[i].name;
            break;
        }
        sources[jobs[i].name] = { jobs[i].target, files[i].content };
        koper_host::add_file( jobs[i].name, files[i].content );
    }
    if ( !problem.empty() )
        for ( const auto& job : jobs ) fs::remove( job.fresh, error );

    koper_host::finish_save( problem.empty(), problem.empty() ? "In the same folder" : problem );
}

bool keeps( const std::string& name ) {
    std::error_code error;
    return !sources.count( name ) && fs::exists( folder / name, error );
}

bool add_all( const fs::path& path ) {
    std::error_code error;
    sources.clear();
    koper_host::look_for_files( keeps );
    folder = fs::is_directory( path, error ) ? path : path.parent_path();
    if ( fs::is_regular_file( path, error ) ) add( path );
    else if ( fs::is_directory( path, error ) )
        for ( const auto& entry : fs::directory_iterator( path, error ) ) {
            if ( entry.is_regular_file( error ) ) add( entry.path() );
        }
    else return false;

    koper_host::publish_files();
    return true;
}

void run( uint32_t duration ) {
    for ( const uint32_t end = test_clock + duration; test_clock < end; ) {
        test_clock += 16;
        koper_host::wake();
        koper_host::step( test_clock );
        save_changes();
    }
}

void play( const std::string& script ) {
    std::istringstream steps( script );
    std::string step;

    while ( std::getline( steps, step, ';' ) ) {
        std::istringstream in( step );
        std::string action;
        in >> action;

        if ( action == "tap" ) {
            int x = 0, y = 0;
            in >> x >> y;
            koper_host::touch( x, y, true );
            run( 60 );
            koper_host::touch( x, y, false );
            run( 700 );
        } else if ( action == "drag" ) {
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
            in >> x0 >> y0 >> x1 >> y1;
            constexpr int STEPS = 20;
            for ( int i = 0; i <= STEPS; ++i ) {
                koper_host::touch( x0 + ( x1 - x0 ) * i / STEPS, y0 + ( y1 - y0 ) * i / STEPS, true );
                run( 32 );
            }
            koper_host::touch( x1, y1, false );
            run( 700 );
        } else if ( action == "pinch" ) {
            float factor = 1, x = 0, y = 0;
            in >> factor >> x >> y;
            pocketos::koper::pinch( factor, x, y );
            run( 700 );
        } else if ( action == "type" ) {
            std::string text;
            std::getline( in >> std::ws, text );
            for ( const char c : text ) koper_host::key( uint8_t( c ) );
            run( 200 );
        } else if ( action == "erase" ) {
            int number = 1;
            in >> number;
            while ( number-- > 0 ) koper_host::key( TextKeyErase );
            run( 200 );
        } else if ( action == "enter" ) {
            koper_host::key( TextKeySubmit );
            run( 700 );
        } else if ( action == "wait" ) {
            uint32_t ms = 0;
            in >> ms;
            run( ms );
        } else if ( !action.empty() ) {
            std::fprintf( stderr, "Unknown step: %s\n", action.c_str() );
        }
    }
}

bool save( const char* path ) {
    std::FILE* file = std::fopen( path, "wb" );
    if ( !file ) return false;

    std::fprintf( file, "P6\n%d %d\n255\n", width, height );
    const uint16_t* pixel = koper_host::pixels();
    for ( int i = 0; i < width * height; ++i, ++pixel ) {
        const unsigned char rgb[] = { static_cast<unsigned char>( ( *pixel >> 11 ) * 255 / 31 ),
            static_cast<unsigned char>( ( *pixel >> 5 & 63 ) * 255 / 63 ),
            static_cast<unsigned char>( ( *pixel & 31 ) * 255 / 31 ) };
        std::fwrite( rgb, 1, sizeof( rgb ), file );
    }
    return std::fclose( file ) == 0;
}

int window() {
    if ( SDL_Init( SDL_INIT_VIDEO ) != 0 ) {
        std::fprintf( stderr, "No window: %s\n", SDL_GetError() );
        return 1;
    }

    SDL_Window* view = SDL_CreateWindow( "RIZZISTA - PocketOS Labs", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width,
        height, SDL_WINDOW_RESIZABLE );
    SDL_Renderer* renderer = view ? SDL_CreateRenderer( view, -1, SDL_RENDERER_PRESENTVSYNC ) : nullptr;
    SDL_Texture* texture = renderer ? SDL_CreateTexture( renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
        width, height ) : nullptr;
    if ( !texture ) {
        std::fprintf( stderr, "No window: %s\n", SDL_GetError() );
        SDL_Quit();
        return 1;
    }

    // The renderer also converts mouse positions to PocketOS pixels.
    SDL_RenderSetLogicalSize( renderer, width, height );
    int x = width / 2, y = height / 2;
    koper_host::has_keyboard( true );
    SDL_StartTextInput();

    while ( !pocketos::koper::may_close() ) {
        for ( SDL_Event e; SDL_PollEvent( &e ); ) {
            switch ( e.type ) {
            case SDL_QUIT:
                koper_host::cancel_edit();
                pocketos::koper::ask_to_close();
                koper_host::wake();
                break;
            case SDL_MOUSEBUTTONDOWN:
            case SDL_MOUSEBUTTONUP:
                if ( e.button.button == SDL_BUTTON_LEFT )
                    koper_host::touch( e.button.x, e.button.y, e.type == SDL_MOUSEBUTTONDOWN );
                break;
            case SDL_MOUSEMOTION:
                x = e.motion.x;
                y = e.motion.y;
                if ( e.motion.state & SDL_BUTTON_LMASK ) koper_host::touch( x, y, true );
                break;
            case SDL_MOUSEWHEEL:
                pocketos::koper::pinch( e.wheel.y > 0 ? 1.2f : 1 / 1.2f, float( x ), float( y ) );
                koper_host::wake();
                break;
            case SDL_TEXTINPUT:
                for ( const char* c = e.text.text; *c; ++c )
                    if ( *c >= 32 && *c < 127 ) koper_host::key( uint16_t( *c ) );
                break;
            case SDL_KEYDOWN:
                switch ( e.key.keysym.sym ) {
                case SDLK_RETURN:
                case SDLK_KP_ENTER: koper_host::key( TextKeySubmit ); break;
                case SDLK_ESCAPE: koper_host::key( TextKeyCancel ); break;
                case SDLK_BACKSPACE: koper_host::key( TextKeyErase ); break;
                case SDLK_LEFT: koper_host::key( TextKeyLeft ); break;
                case SDLK_RIGHT: koper_host::key( TextKeyRight ); break;
                default: break;
                }
                break;
            case SDL_DROPFILE:
                // Changes that are not saved are worth more than a dropped file.
                if ( pocketos::koper::unsaved() ) {
                    pocketos::koper::refuse_files();
                    koper_host::wake();
                } else {
                    koper_host::clear_files();
                    add_all( e.drop.file );
                }
                SDL_free( e.drop.file );
                break;
            default:
                break;
            }
        }

        koper_host::step( SDL_GetTicks() );
        save_changes();
        SDL_UpdateTexture( texture, nullptr, koper_host::pixels(), width * 2 );
        SDL_RenderClear( renderer );
        SDL_RenderCopy( renderer, texture, nullptr, nullptr );
        SDL_RenderPresent( renderer );
        SDL_Delay( 5 );
    }

    SDL_DestroyTexture( texture );
    SDL_DestroyRenderer( renderer );
    SDL_DestroyWindow( view );
    SDL_Quit();
    return 0;
}

} // namespace


int main( int argc, char** argv ) {
    const char* input = nullptr;
    const char* shot = nullptr;
    const char* script = "";

    for ( int i = 1; i < argc; ++i ) {
        const bool more = i + 1 < argc;
        if ( !std::strcmp( argv[i], "--studio" ) ) pocketos::koper::enable_studio( true );
        else if ( !std::strcmp( argv[i], "--shot" ) && more ) shot = argv[++i];
        else if ( !std::strcmp( argv[i], "--do" ) && more ) script = argv[++i];
        else if ( !std::strcmp( argv[i], "--size" ) && more ) std::sscanf( argv[++i], "%dx%d", &width, &height );
        else input = argv[i];
    }

    if ( width < 480 || height < 480 || width > 2560 || height > 2560 ) {
        std::fprintf( stderr, "Choose a size from 480x480 to 2560x2560\n" );
        return 2;
    }

    if ( !koper_host::start( width, height ) ) {
        std::fprintf( stderr, "PocketOS did not start\n" );
        return 1;
    }

    if ( shot ) run( 4000 );
    if ( input && !add_all( input ) ) {
        std::fprintf( stderr, "Cannot open %s\n", input );
        return 1;
    }

    if ( !shot ) return window();

    run( 1000 );
    play( script );
    return save( shot ) ? 0 : 1;
}
