//
//  ####   ###  ####
//  #   # #   # #   #
//  ####  #   # #   #
//  #  #  #   # #   #
//  #   #  ###  ####
//  PocketOS - Runtime on Demand - freestanding wasm32 host
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/console.h"
#include "pocketos/registry_schema.h"
#include "pocketos/contract_backends.h"
#include "pocketos/contracts/Console.h"
#include "pocketos/contracts/Clock.h"
#include "runtime/vm_instance.h"
#include "abi/contract_operations.h"
#include "ram_filesystem.h"
#include "neith.h"
#include "boot_identity.h"
#include "todo_radio.h"
#include "registry_lifetime.h"

extern "C" {
__attribute__( ( import_module( "rod_host" ), import_name( "monotonic_us" ) ) ) uint64_t host_micros();
__attribute__( ( import_module( "rod_host" ), import_name( "utc_seconds" ) ) ) int64_t host_seconds();
__attribute__( ( import_module( "rod_host" ), import_name( "utc_date" ) ) ) uint32_t host_date( int64_t );
}

extern "C" int atexit( void ( * )() ) { return 0; }

PocketOSApp* pocket_os_default_apps( size_t& count ) {
    static PocketOSApp app{};
    pocketos::str_copy( app.id, sizeof( app.id ), "VMHOST" );
    app.description = "Runtime on Demand PVM1 host";
    app.permissions = PocketOSPermissionPeripherals | PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite;
    app.manifest = { "VM host", POCKETOS_VERSION, POCKETOS_VERSION, PocketOSCapabilityNone,
        PocketOSCapabilitySerial | PocketOSCapabilityStorage };
    count = 1;
    return &app;
}

namespace {
constexpr unsigned TextCapacity = 32768;
uint8_t input[768]{}, result[512]{};
char text[TextCapacity]{};
unsigned result_size = 0, text_size = 0;
int32_t abi_result = 0;
bool text_overflow = false;
bool boot_ready = false;
uint64_t started = 0;
PocketOSVmInstance vm;
alignas( PocketOS ) unsigned char core_storage[sizeof( PocketOS )];
PocketOS* os = nullptr;
rod::Todo todo;
rod::RegistryPreferences preferences;
bool restore_open = true;
rod::TodoRadio todo_radio;
uint64_t local_euid = 0;
NeithPacket held_packet{};
bool held = false;
static_assert( rod::TodoFrame <= NEITH_MAX_PAYLOAD, "TODO must fit one NEITH packet" );

bool publish_todo() {
    auto& registry = os->state_->service_registry;
    const auto now = os->clock_millis();
    return registry.set( "/TODO/count", PocketOSValue::integer( int( todo.count() ) ), now ) &&
        registry.set( "/TODO/pending", PocketOSValue::integer( int( todo.pending() ) ), now );
}

bool send_todo( uint64_t destination, const uint8_t* bytes, unsigned n ) {
    return neith_unicast( destination, bytes, n );
}

void service_todo() {
    if ( !todo_radio.active() || held ) return;
    NeithPacket packet{};
    if ( !neith_receive( packet ) ) return;
    if ( !rod::TodoRadio::reserved( packet.payload, packet.length ) ) {
        // Preserve ordinary application traffic, including zero-length packets.
        held_packet = packet; held = true;
        return;
    }
    if ( todo_radio.receive( todo, local_euid, packet.source, packet.destination,
                             packet.payload, packet.length, send_todo ) ) publish_todo();
}

bool receive_application( NeithPacket& packet ) {
    if ( held ) { packet = held_packet; held = false; return true; }
    if ( !neith_receive( packet ) ) return false;
    if ( todo_radio.active() && rod::TodoRadio::reserved( packet.payload, packet.length ) ) {
        if ( todo_radio.receive( todo, local_euid, packet.source, packet.destination,
                                 packet.payload, packet.length, send_todo ) ) publish_todo();
        return false;
    }
    return true;
}

void append( const char* line ) {
    const size_t n = strlen( line );
    if ( n + 1 >= TextCapacity - text_size ) { text_overflow = true; return; }
    memcpy( text + text_size, line, n );
    text_size += n;
    text[text_size++] = '\n';
    text[text_size] = 0;
}

void clear_result() {
    result_size = text_size = 0;
    text[0] = 0;
    text_overflow = false;
    abi_result = 0;
}

class GuestConsole final : public Console {
public:
    uint32_t available() const override { return in_size_; }
    uint32_t read( void* data, uint32_t cap ) override {
        const auto n = cap < in_size_ ? cap : in_size_;
        if ( n ) { memcpy( data, in_, n ); memmove( in_, in_ + n, in_size_ - n ); }
        in_size_ -= n;
        return n;
    }
    uint32_t write( const void* data, uint32_t size ) override {
        const auto room = uint32_t( sizeof( out_ ) ) - out_size_;
        const auto n = size < room ? size : room;
        if ( n ) memcpy( out_ + out_size_, data, n );
        out_size_ += n;
        return n;
    }
    bool feed( const uint8_t* data, unsigned n ) {
        if ( n > sizeof( in_ ) - in_size_ ) return false;
        memcpy( in_ + in_size_, data, n );
        in_size_ += n;
        return true;
    }
    void drain() { memcpy( result, out_, out_size_ ); result_size = out_size_; out_size_ = 0; }
    bool send_neith( uint64_t destination ) {
        // Preserve the console output if NEITH cannot accept the whole message.
        if ( !out_size_ || out_size_ > NEITH_MAX_PAYLOAD ||
            !neith_unicast( destination, out_, out_size_ ) ) return false;
        out_size_ = 0;
        return true;
    }
    bool can_receive_neith() const { return in_size_ <= sizeof( in_ ) - NEITH_MAX_PAYLOAD; }
private:
    uint8_t in_[512]{}, out_[512]{};
    uint32_t in_size_ = 0, out_size_ = 0;
};

class HostClock final : public Clock {
public:
    bool get( DateTime& value ) const override {
        const auto seconds = now();
        if ( seconds < 0 ) return false;
        const auto date = host_date( seconds );
        if ( !date ) return false;
        const auto day_seconds = uint32_t( seconds % 86400 );
        value = { { uint16_t( date / 10000 ), uint8_t( date / 100 % 100 ), uint8_t( date % 100 ) },
            { uint8_t( day_seconds / 3600 ), uint8_t( day_seconds / 60 % 60 ), uint8_t( day_seconds % 60 ) } };
        return true;
    }
    bool get_time( Time& value ) const override { DateTime dt{}; if ( !get( dt ) ) return false; value = dt.time; return true; }
    bool get_date( Date& value ) const override { DateTime dt{}; if ( !get( dt ) ) return false; value = dt.date; return true; }
    int64_t now() const override { return host_seconds(); }
    bool set_time( const Time& ) override { return false; }
    bool set_date( const Date& ) override { return false; }
    bool set( const DateTime& ) override { return false; }
};

GuestConsole guest;
HostClock clock;
rod::RamFilesystem files;
PocketOSContractBackends backends{};

void update( void*, PocketOSPlatformState* state ) {
    state->serial_ready = state->storage_ready = true;
    Clock::DateTime utc{};
    state->rtc_ready = clock.get( utc );
    if ( state->rtc_ready ) {
        state->rtc_year = utc.date.year;
        state->rtc_month = utc.date.month;
        state->rtc_day = utc.date.day;
        state->rtc_hour = utc.time.hour;
        state->rtc_minute = utc.time.minute;
        state->rtc_second = utc.time.second;
    }
}

// Grants are a host policy, never supplied by a remote request or PVM package.
bool contract( void*, uint16_t op ) {
    return ( op >= 15 && op <= 17 ) || ( op >= 21 && op <= 24 ) || ( op >= 34 && op <= 48 ) ||
        ( op >= 72 && op <= 74 ) || op == 80 || op == 83 || op == 84;
}

bool equal( const char* span, size_t size, const char* literal ) {
    if ( size != strlen( literal ) ) return false;
    for ( size_t i = 0; i < size; ++i ) if ( span[i] != literal[i] ) return false;
    return true;
}

bool service( void*, bool write, const char* name, size_t sn, const char* key, size_t kn ) {
    if ( equal( name, sn, "IDENTITY" ) ) return !write && equal( key, kn, "euid" );
    if ( equal( name, sn, "NEITH" ) ) return !write && equal( key, kn, "address" );
    if ( equal( name, sn, "TODO" ) ) return !write && ( equal( key, kn, "count" ) || equal( key, kn, "pending" ) );
    if ( !equal( name, sn, "SYSINFO" ) ) return false;
    if ( equal( key, kn, "target_fps" ) || equal( key, kn, "animations" ) ) return true;
    return !write && ( equal( key, kn, "version" ) || equal( key, kn, "uptime_ms" ) );
}

bool load( PocketOSVmInstance& instance, const uint8_t* bytes, size_t n ) {
    return instance.load( *os, "VMHOST", bytes, n, service, nullptr, contract, nullptr );
}

void status( const PocketOSVmInstance& instance ) {
    const auto& state = instance.vm();
    const char* states[] = { "Empty", "Loaded", "Active", "Exited", "Faulted" };
    const char* statuses[] = { "Empty", "Ready", "Running", "Halted", "InvalidPackage", "InvalidInstruction",
        "MemoryBounds", "BudgetExceeded", "HostFailure", "InvalidValue", "TimeBudgetExceeded" };
    char line[180]{};
    snprintf( line, sizeof( line ), "VM %s: %s, ABI %d, memory %u bytes, pc=%u opcode=%u instructions=%u elapsed_us=%u",
        states[unsigned( instance.state() )], statuses[unsigned( state.status )], int( state.host_status ),
        unsigned( state.memory_size ), unsigned( state.last_pc ), unsigned( state.last_opcode ),
        unsigned( state.instructions_executed ), unsigned( state.elapsed_us ) );
    append( line );
}

void put64( uint8_t* p, uint64_t value ) {
    for ( unsigned i = 0; i < 8; ++i ) p[i] = uint8_t( value >> ( i * 8 ) );
}

uint32_t get32( const uint8_t* p ) {
    return uint32_t( p[0] ) | uint32_t( p[1] ) << 8 | uint32_t( p[2] ) << 16 | uint32_t( p[3] ) << 24;
}

// A one-shot call is itself a real PVM1 program, exactly as linux_console.
bool call( unsigned id, unsigned n ) {
    if ( vm.state() == PocketOSVmInstanceState::Active || !id || id > POCKETOS_CONTRACT_OPERATION_COUNT || n > 128 ) return false;
    uint8_t package[768]{};
    memcpy( package, "PVM1", 4 );
    size_t cursor = POCKETOS_VM_HEADER_BYTES;
    auto put16 = [&]( size_t pos, unsigned value ) { package[pos] = uint8_t( value ); package[pos + 1] = uint8_t( value >> 8 ); };
    auto emit16 = [&]( unsigned value ) { put16( cursor, value ); cursor += 2; };
    for ( unsigned i = 0; i < n; i += 4 ) {
        package[cursor++] = 0x09;
        emit16( i );
        for ( unsigned j = 0; j < 4; ++j ) package[cursor++] = i + j < n ? input[i + j] : 0;
    }
    package[cursor++] = 0x13;
    const unsigned args[] = { id, 0, n, 128, 376, 504 };
    for ( unsigned value : args ) emit16( value );
    package[cursor++] = 0;
    const unsigned idle = cursor - POCKETOS_VM_HEADER_BYTES;
    package[cursor++] = 0;
    put16( 4, 512 ); put16( 6, cursor - POCKETOS_VM_HEADER_BYTES );
    put16( 10, idle ); put16( 12, idle ); put16( 14, idle );

    PocketOSVmInstance single;
    if ( !load( single, package, cursor ) || !single.start() ) { status( single ); return false; }
    const auto* memory = single.vm().memory;
    abi_result = int32_t( get32( memory + 504 ) );
    result_size = get32( memory + 508 );
    if ( result_size > 376 ) { result_size = 0; return false; }
    memcpy( result, memory + 128, result_size );
    return single.stop();
}

bool path( unsigned n ) {
    if ( !n || n > 95 || input[0] != '/' ) return false;
    for ( unsigned i = 0; i < n; ++i ) {
        const char c = char( input[i] );
        if ( !( ( c >= 'A' && c <= 'Z' ) || ( c >= 'a' && c <= 'z' ) ||
            ( c >= '0' && c <= '9' ) || c == '/' || c == '_' || c == '-' || c == '.' ) ) return false;
    }
    input[n] = 0;
    return true;
}

// Keep layer identity: a DRIVER key and SERVICE key may have the same path.
const char* registry_groups[] = { "CORE", "DRIVERS", "SERVICES", "APPS" };

void registry_line( const char* group, const char* path, const PocketOSValue& v ) {
    char value[96]{}, line[220]{};
    switch ( v.type ) {
    case PocketOSValueType::Bool: pocketos::str_copy( value, sizeof( value ), v.b ? "true" : "false" ); break;
    case PocketOSValueType::Int: snprintf( value, sizeof( value ), "%d", int( v.i ) ); break;
    case PocketOSValueType::Float: snprintf( value, sizeof( value ), "%.6f", double( v.f ) ); break;
    case PocketOSValueType::String: pocketos::str_copy( value, sizeof( value ), v.s ); break;
    default: pocketos::str_copy( value, sizeof( value ), "-" ); break;
    }
    snprintf( line, sizeof( line ), "%s %s [%s] = %s", group, path,
        pocketos_registry::type_name( v.type ), value );
    append( line );
}

bool subtree( const char* path, const char* prefix ) {
    const size_t n = strlen( prefix );
    return rod::prefix( path, prefix ) && ( !path[n] || path[n] == '/' || prefix[n - 1] == '/' );
}

bool namespaced( const char* query, bool exact ) {
    bool found = false;
    auto offer = [&]( const char* group, const char* key, const PocketOSValue& value ) {
        if ( exact ? pocketos::str_eq( query, key ) : subtree( key, query ) ) {
            registry_line( group, key, value );
            found = true;
        }
    };
    if ( subtree( query, "/persistent" ) ) {
        offer( "PERSISTENT", "/persistent/IDENTITY/theme", PocketOSValue::string( preferences.theme ? "DARK" : "LIGHT" ) );
        offer( "PERSISTENT", "/persistent/SYSINFO/target_fps", PocketOSValue::integer( preferences.fps ) );
        offer( "PERSISTENT", "/persistent/SYSINFO/animations", PocketOSValue::boolean( preferences.animations ) );
    } else {
        offer( "VOLATILE", "/volatile/CLOCK/time_ms", PocketOSValue::integer( int32_t( os->clock_millis() ) ) );
        offer( "VOLATILE", "/volatile/IDENTITY/theme", PocketOSValue::string( os->state_->theme_dark ? "DARK" : "LIGHT" ) );
        for ( size_t i = 0; i < pocketos::registry_count( *os ); ++i ) {
            PocketOSRegistryRow row{};
            if ( !pocketos::registry_read( *os, i, row ) ) continue;
            char key[96]{};
            snprintf( key, sizeof( key ), "/volatile/%s%s", registry_groups[unsigned( row.layer )], row.path );
            offer( "VOLATILE", key, row.value );
            // Service shorthand is convenient; enumeration uses canonical layer paths.
            if ( exact && !found && row.layer == PocketOSRegistryLayer::Services ) {
                snprintf( key, sizeof( key ), "/volatile%s", row.path );
                offer( "VOLATILE", key, row.value );
            }
        }
    }
    return !text_overflow && ( !exact || found );
}

bool lifetime_path( const char* query ) {
    return subtree( query, "/volatile" ) || subtree( query, "/persistent" );
}

bool registry_list( unsigned n ) {
    if ( !path( n ) ) return false;
    const char* query = reinterpret_cast<char*>( input );
    if ( lifetime_path( query ) ) return namespaced( query, false );
    for ( size_t i = 0; i < pocketos::registry_count( *os ); ++i ) {
        PocketOSRegistryRow row{};
        if ( !pocketos::registry_read( *os, i, row ) || !rod::prefix( row.path, query ) ) continue;
        registry_line( registry_groups[unsigned( row.layer )], row.path, row.value );
    }
    return !text_overflow;
}

bool apply_preferences( const rod::RegistryPreferences& candidate ) {
    if ( !candidate.valid() ) return false;
    // These controls already exist in the frozen typed Core schema.
    // They were published at boot; no new entries or permissions are needed.
    if ( !os->app_service_set_checked( "SYSINFO", "target_fps", PocketOSValue::integer( candidate.fps ) ) ||
         !os->app_service_set_checked( "SYSINFO", "animations", PocketOSValue::boolean( candidate.animations ) ) ) return false;
    os->state_->theme_dark = candidate.theme != 0;
    preferences = candidate;
    return true;
}

bool registry_set( unsigned n, int value ) {
    if ( !path( n ) ) return false;
    auto candidate = preferences;
    const char* query = reinterpret_cast<char*>( input );
    // No implicit persistence of legacy/PVM writes. Only explicit preferences.
    if ( pocketos::str_eq( query, "/persistent/IDENTITY/theme" ) && value >= 0 && value <= 1 ) {
        candidate.theme = uint8_t( value );
        os->state_->theme_dark = value != 0;
    } else if ( pocketos::str_eq( query, "/persistent/SYSINFO/target_fps" ) && value >= 10 && value <= 60 ) {
        if ( !os->app_service_set_checked( "SYSINFO", "target_fps", PocketOSValue::integer( value ) ) ) return false;
        candidate.fps = uint8_t( value );
    } else if ( pocketos::str_eq( query, "/persistent/SYSINFO/animations" ) && value >= 0 && value <= 1 ) {
        if ( !os->app_service_set_checked( "SYSINFO", "animations", PocketOSValue::boolean( value != 0 ) ) ) return false;
        candidate.animations = uint8_t( value );
    } else return false;
    preferences = candidate;
    return namespaced( query, true );
}

} // namespace

// Explicit export ABI; no WASI, libc, browser, filesystem or socket host import.
extern "C" int rod_init( uint64_t euid ) {
    if ( os || !rod::valid_euid( euid ) ) return 0;
    started = host_micros();
    backends.console = &guest; backends.clock = &clock; backends.filesystem = &files;
    PocketOSPlatform p{};
    p.video_format = PocketOSPixelFormat::None;
    p.init = []( void* user, PocketOSPlatformState* state ) { update( user, state ); return true; };
    p.update = update;
    p.monotonic_micros = []( void* ) { return host_micros() - started; };
    p.micros = []( void* ) { return uint32_t( host_micros() - started ); };
    p.millis = []( void* ) { return uint32_t( ( host_micros() - started ) / 1000 ); };
    p.serial_write = p.console_write = []( void*, const char* line ) { append( line ); };
    p.contract_backends = &backends;
    p.storage_open = []( void*, const char* path, uint8_t mode, void*& handle ) {
        File* file = nullptr; const auto code = files.open( path, File::Mode( mode ), file ); handle = file; return uint8_t( code );
    };
    p.storage_replace = []( void*, const char* path, const void* data, uint32_t size ) { return uint8_t( files.update( path, data, size ) ); };
    p.storage_read = []( void*, const char* path, void* data, size_t cap, size_t* size ) {
        uint32_t bytes = 0;
        const auto code = files.read( path, data, uint32_t( cap ), bytes );
        if ( size ) *size = bytes;
        return code == File::Result::Ok;
    };
    p.storage_read_checked = []( void*, const char* path, void* data, size_t cap, size_t* size ) {
        uint32_t bytes = 0;
        const auto code = files.read( path, data, uint32_t( cap ), bytes );
        if ( size ) *size = bytes;
        switch ( code ) {
        case File::Result::Ok: return PocketOSStorageResult::Ok;
        case File::Result::NotFound: return PocketOSStorageResult::Missing;
        case File::Result::BufferTooSmall: return PocketOSStorageResult::BufferTooSmall;
        case File::Result::InvalidArgument: return PocketOSStorageResult::InvalidArgument;
        default: return PocketOSStorageResult::IoError;
        }
    };
    p.storage_write = []( void*, const char* path, const void* data, size_t size ) {
        uint32_t previous = 0;
        const auto code = files.get_size( path, previous ) == File::Result::Ok ?
            files.update( path, data, uint32_t( size ) ) : files.create( path, data, uint32_t( size ) );
        return code == File::Result::Ok;
    };
    os = new ( core_storage ) PocketOS( p );
    if ( !os->init() || os->state_->graphics.ready() ) return 0;
    if ( !neith_init( euid ) || !rod::publish_boot_identity( *os, euid, true ) || !publish_todo() ) return 0;
    local_euid = euid;

    boot_ready = true;
    os->loop();
    preferences = { uint8_t( os->state_->theme_dark ), uint8_t( os->state_->target_fps ), uint8_t( os->state_->animations ) };
    clear_result();
    return 1;
}

extern "C" uint8_t* rod_input() { return input; }
extern "C" const uint8_t* rod_data() { return result; }
extern "C" unsigned rod_data_size() { return result_size; }
extern "C" const char* rod_text() { return text; }
extern "C" unsigned rod_text_size() { return text_size; }
extern "C" int rod_abi() { return abi_result; }

extern "C" int rod_exec( unsigned op, unsigned n, int a, int b, int c, int d, int e, int f ) {
    if ( !boot_ready || n > sizeof( input ) ) return 0;
    clear_result();
    // Trusted host restore is one-shot, before any command can observe state.
    if ( op == 28 ) {
        if ( !restore_open ) return 0;
        restore_open = false;
        rod::RegistryPreferences candidate;
        return rod::RegistryPreferences::decode( input, n, candidate ) && apply_preferences( candidate );
    }
    restore_open = false;
    os->loop();
    clear_result();
    bool ok = false;
    switch ( op ) {
    case 0: ok = pocket_os_console_execute( *os, "version" ); break;
    case 1: ok = pocket_os_console_execute( *os, "core status" ); break;
    case 2: ok = registry_list( n ); break;
    case 3: {
        if ( !path( n ) ) break;
        const char* query = reinterpret_cast<char*>( input );
        if ( lifetime_path( query ) ) { ok = namespaced( query, true ); break; }
        if ( n > 59 ) break;
        char line[80]{}; snprintf( line, sizeof( line ), "registry get %s", query );
        ok = pocket_os_console_execute( *os, line ); break;
    }
    case 4: status( vm ); ok = true; break;
    case 5: ok = call( unsigned( a ), n ); break;
    case 6: ok = load( vm, input, n ); status( vm ); break;
    case 7: ok = vm.start(); status( vm ); break;
    case 8: ok = vm.update(); status( vm ); break;
    case 9: ok = vm.stop(); status( vm ); break;
    case 10: {
        if ( a < 0 || a >= 20 || b < INT16_MIN || b > INT16_MAX || c < INT16_MIN || c > INT16_MAX ||
            d < INT16_MIN || d > INT16_MAX || e < INT16_MIN || e > INT16_MAX || f < 0 ) break;
        const PocketOSAbiEvent event{ sizeof( PocketOSAbiEvent ), uint32_t( a ), int16_t( b ), int16_t( c ), int16_t( d ), int16_t( e ), uint32_t( f ) };
        ok = vm.event( event ); status( vm ); break;
    }
    case 11: {
        const size_t size = vm.vm().memory_size;
        if ( a < 0 || b < 0 || size_t( a ) > size || size_t( b ) > size - size_t( a ) ) break;
        result_size = unsigned( b ); memcpy( result, vm.vm().memory + a, result_size ); ok = true; break;
    }
    case 12: ok = guest.feed( input, n ); break;
    case 13: guest.drain(); ok = true; break;
    // Labs-only native NEITH calls. These are not new PVM1 Contract IDs.
    // 14 is retired: only rod_init may assign the local NEITH identity.
    case 15: ok = n <= NEITH_MAX_PAYLOAD &&
        neith_unicast( rod::euid_from_words( uint32_t( a ), uint32_t( b ) ), input, n ); break;
    case 16: ok = n <= NEITH_MAX_PAYLOAD && neith_broadcast( input, n ); break;
    case 17:
        if ( n == 0 ) { neith_update( uint32_t( a ) ); service_todo(); ok = true; }
        break;
    case 19: ok = n == 0 && guest.send_neith( rod::euid_from_words( uint32_t( a ), uint32_t( b ) ) ); break;
    case 18:
    case 20: {
        if ( n != 0 || ( op == 20 && !guest.can_receive_neith() ) ) break;
        NeithPacket packet{};
        if ( receive_application( packet ) ) {
            if ( op == 20 && !guest.feed( packet.payload, packet.length ) ) break;
            put64( result, packet.source );
            put64( result + 8, packet.destination );
            memcpy( result + 16, packet.payload, packet.length );
            result_size = 16 + packet.length;
        }
        ok = true; // Empty inbox is a normal result, including after a tick.
        break;
    }
    // Labs native ABI, deliberately outside the frozen PVM1 Contract table.
    case 21:
        result_size = todo.apply( unsigned( a ), input, n, result );
        ok = publish_todo();
        break;
    case 22: {
        // Trusted host provisioning only; never exposed in request schemas.
        const auto peer = rod::euid_from_words( uint32_t( a ), uint32_t( b ) );
        if ( n == 16 && peer != local_euid && ( c == 0 || c == 1 ) )
            ok = todo_radio.pair( peer, input, c == 1 );
        memset( input, 0, sizeof( input ) );
        break;
    }
    case 23:
        ok = todo_radio.request( local_euid, rod::euid_from_words( uint32_t( a ), uint32_t( b ) ),
                                 unsigned( c ), input, n, send_todo );
        break;
    case 24:
        if ( !n ) { result_size = todo_radio.reply( result ); ok = true; }
        break;
    case 25:
        if ( !n ) { todo_radio.cancel(); ok = true; }
        break;
    // Trusted local host only; never new PVM1 Contract IDs.
    case 26: ok = registry_set( n, a ); break;
    case 27:
        if ( !n ) { preferences.encode( result ); result_size = rod::RegistryPreferences::Bytes; ok = true; }
        break;
    default: break;
    }
    return ok && !text_overflow;
}
