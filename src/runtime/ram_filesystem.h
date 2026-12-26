//
//  ####   ###  #   #
//  #   # #   # ## ##
//  ####  ##### # # #
//  #  #  #   # #   #
//  #   # #   # #   #
//  PocketOS - Runtime on Demand - isolated fixed RAM filesystem
//
#pragma once

// Includes
#include "pocketos/internal.h"
#include "pocketos/contracts/Filesystem.h"

namespace rod {

inline bool prefix( const char* text, const char* part ) {
    while ( *part ) if ( *text++ != *part++ ) return false;
    return true;
}

class RamFilesystem final : public Filesystem {
    static constexpr uint32_t Capacity = 4096;
    struct Entry {
        char path[144]{};
        uint8_t bytes[Capacity]{};
        uint32_t length = 0;
    };

    class Cursor final : public File {
    public:
        Cursor( Entry& entry, bool writable, bool& used ) : entry_( entry ), writable_( writable ), used_( used ) {}
        ~Cursor() override { used_ = false; }

        Result read( void* data, uint32_t cap, uint32_t& n ) override {
            n = 0;
            if ( closed_ || ( cap && !data ) ) return Result::InvalidArgument;
            n = cap < entry_.length - position_ ? cap : entry_.length - position_;
            if ( n ) memcpy( data, entry_.bytes + position_, n );
            position_ += n;
            return Result::Ok;
        }

        Result write( const void* data, uint32_t size, uint32_t& n ) override {
            n = 0;
            if ( closed_ || ( size && !data ) ) return Result::InvalidArgument;
            if ( !writable_ ) return Result::AccessDenied;
            if ( size > Capacity - position_ ) return Result::NoSpace;
            if ( size ) memcpy( entry_.bytes + position_, data, size );
            position_ += size;
            if ( position_ > entry_.length ) entry_.length = position_;
            n = size;
            return Result::Ok;
        }

        Result seek( uint32_t position ) override {
            if ( closed_ || position > entry_.length ) return Result::InvalidArgument;
            position_ = position;
            return Result::Ok;
        }

        Result tell( uint32_t& n ) const override {
            n = closed_ ? 0 : position_;
            return closed_ ? Result::InvalidArgument : Result::Ok;
        }

        Result size( uint32_t& n ) const override {
            n = closed_ ? 0 : entry_.length;
            return closed_ ? Result::InvalidArgument : Result::Ok;
        }

        Result flush() override { return closed_ ? Result::InvalidArgument : Result::Ok; }
        Result close() override { closed_ = true; return Result::Ok; }

    private:
        Entry& entry_;
        bool writable_, &used_;
        bool closed_ = false;
        uint32_t position_ = 0;
    };

public:
    Result open( const char* path, File::Mode mode, File*& file ) override {
        file = nullptr;
        if ( !valid( path ) || mode > File::Mode::Truncate ) return Result::InvalidArgument;
        if ( used_ ) return Result::AccessDenied;

        Entry* entry = find( path );
        if ( entry && mode == File::Mode::CreateNew ) return Result::AlreadyExists;
        if ( !entry && ( mode == File::Mode::Read || mode == File::Mode::ReadWrite ) ) return Result::NotFound;
        if ( !entry ) {
            if ( conflicts( path ) ) return Result::InvalidArgument;
            entry = find( "" );
            if ( !entry ) return Result::NoSpace;
            pocketos::str_copy( entry->path, sizeof( entry->path ), path );
            entry->length = 0;
        }
        if ( mode == File::Mode::Truncate ) entry->length = 0;
        used_ = true;
        file = new ( cursor_ ) Cursor( *entry, mode != File::Mode::Read, used_ );
        return Result::Ok;
    }

    Result create( const char* path, const void* bytes, uint32_t size ) override {
        if ( ( size && !bytes ) || !valid( path ) ) return Result::InvalidArgument;
        if ( size > Capacity ) return Result::NoSpace;
        File* file = nullptr;
        const auto opened = open( path, File::Mode::CreateNew, file );
        if ( opened != Result::Ok ) return opened;
        uint32_t written = 0;
        const auto result = file->write( bytes, size, written );
        file->close();
        delete file;
        return result;
    }

    Result update( const char* path, const void* bytes, uint32_t size ) override {
        if ( ( size && !bytes ) || !valid( path ) ) return Result::InvalidArgument;
        if ( used_ ) return Result::AccessDenied;
        auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        if ( size > Capacity ) return Result::NoSpace;
        if ( size ) memmove( entry->bytes, bytes, size );
        entry->length = size;
        return Result::Ok;
    }

    Result read( const char* path, void* bytes, uint32_t cap, uint32_t& size ) override {
        size = 0;
        if ( ( cap && !bytes ) || !valid( path ) ) return Result::InvalidArgument;
        const auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        size = entry->length;
        if ( size > cap ) return Result::BufferTooSmall;
        if ( size ) memcpy( bytes, entry->bytes, size );
        return Result::Ok;
    }

    Result remove( const char* path ) override {
        if ( !valid( path ) ) return Result::InvalidArgument;
        if ( used_ ) return Result::AccessDenied;
        auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        entry->path[0] = 0;
        entry->length = 0;
        return Result::Ok;
    }

    Result get_size( const char* path, uint32_t& size ) const override {
        size = 0;
        if ( !valid( path ) ) return Result::InvalidArgument;
        const auto* entry = find( path );
        if ( !entry ) return Result::NotFound;
        size = entry->length;
        return Result::Ok;
    }

    Result rename( const char* from, const char* to ) override {
        if ( !valid( from ) || !valid( to ) ) return Result::InvalidArgument;
        if ( used_ ) return Result::AccessDenied;
        auto* entry = find( from );
        if ( !entry ) return Result::NotFound;
        if ( find( to ) ) return Result::AlreadyExists;
        if ( conflicts( to, entry ) ) return Result::InvalidArgument;
        pocketos::str_copy( entry->path, sizeof( entry->path ), to );
        return Result::Ok;
    }

    Result list( const char* path, ListCallback callback, void* context ) const override {
        if ( !path || !callback || ( strcmp( path, "appdata/VMHOST" ) && !valid( path ) ) ) return Result::InvalidArgument;
        char seen[16][144]{};
        unsigned count = 0;
        const size_t n = strlen( path );
        for ( const auto& entry : entries_ ) {
            if ( !prefix( entry.path, path ) || entry.path[n] != '/' ) continue;
            const char* child = entry.path + n + 1;
            char name[144]{};
            size_t i = 0;
            while ( child[i] && child[i] != '/' ) { name[i] = child[i]; ++i; }
            bool duplicate = false;
            for ( unsigned j = 0; j < count; ++j ) if ( !strcmp( seen[j], name ) ) duplicate = true;
            if ( duplicate ) continue;
            pocketos::str_copy( seen[count++], sizeof( name ), name );
            if ( !callback( name, child[i] == '/', context ) ) return Result::Ok;
        }
        return count || !strcmp( path, "appdata/VMHOST" ) ? Result::Ok : Result::NotFound;
    }

private:
    static bool valid( const char* path ) {
        constexpr char root[] = "appdata/VMHOST/";
        if ( !path || !prefix( path, root ) || strlen( path ) >= 144 ) return false;
        const char* p = path + sizeof( root ) - 1;
        const char* segment = p;
        while ( true ) {
            if ( !*p || *p == '/' ) {
                if ( p == segment || p[-1] == '.' ) return false;
                if ( !*p ) return true;
                segment = p + 1;
            } else if ( !( ( *p >= 'a' && *p <= 'z' ) || ( *p >= 'A' && *p <= 'Z' ) ||
                ( *p >= '0' && *p <= '9' ) || *p == '_' || *p == '-' || *p == '.' ) ) return false;
            ++p;
        }
    }

    bool conflicts( const char* path, const Entry* ignore = nullptr ) const {
        for ( const auto& e : entries_ ) {
            if ( &e == ignore || !e.path[0] ) continue;
            if ( ( prefix( e.path, path ) && e.path[strlen( path )] == '/' ) ||
                ( prefix( path, e.path ) && path[strlen( e.path )] == '/' ) ) return true;
        }
        return false;
    }

    const Entry* find( const char* path ) const {
        for ( const auto& e : entries_ ) if ( !strcmp( e.path, path ) ) return &e;
        return nullptr;
    }
    Entry* find( const char* path ) { return const_cast<Entry*>( static_cast<const RamFilesystem*>( this )->find( path ) ); }

    Entry entries_[16]{};
    alignas( Cursor ) unsigned char cursor_[sizeof( Cursor )]{};
    bool used_ = false;
};

} // namespace rod
