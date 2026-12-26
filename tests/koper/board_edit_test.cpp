//
//  PocketOS Labs - RIZZISTA - tests for drawing on a board
//

// Includes
#include "test.h"

#include "../../src/apps/koper/auto_route.h"
#include "../../src/apps/koper/make_board.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

using namespace pocketos::koper;

namespace {

constexpr const char* NAME = "try.kicad_pcb";

std::string content_of( const std::filesystem::path& path ) {
    std::ifstream in( path, std::ios::binary );
    return std::string( std::istreambuf_iterator<char>( in ), {} );
}

DeskPointer desk_of( const std::string& text, const Rules& rules = {} ) {
    auto desk = std::make_shared<Desk>();
    const char* error = desk->open( text, rules );
    if ( error ) std::printf( "%s\n", error );
    return error ? nullptr : desk;
}

// A pad of 1 mm, 5 to the left and right of each part.
std::string part_of( const std::string& name, float x, float y, int left, int right, const std::string& extra = "" ) {
    char text[1400];
    const auto net = []( int n ) { return n == 1 ? "(net 1 \"GND\")" : n == 2 ? "(net 2 \"/A\")" : n == 3 ? "(net 3 \"/B\")" : ""; };
    std::snprintf( text, sizeof( text ), "\n  (footprint \"T:R\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-%012d) %s (at %g %g)\n"
        "    (fp_text reference \"%s\" (at 0 -2) (layer \"F.SilkS\") (effects (font (size 1 1) (thickness 0.15))))\n"
        "    (fp_text value \"1k\" (at 0 2 0 unlocked) (layer \"F.Fab\") (effects (font (size 1 1) (thickness 0.15))))\n"
        "    (fp_rect (start -6 -1) (end 6 1) (stroke (width 0.05) (type solid)) (fill none) (layer \"F.CrtYd\"))\n"
        "    (pad \"1\" thru_hole circle (at -5 0) (size 1.6 1.6) (drill 0.8) (layers \"*.Cu\") %s)\n"
        "    (pad \"2\" thru_hole rect (at 5 0) (size 1.6 1.6) (drill 0.8) (layers \"*.Cu\") %s))",
        int( x * 10 + y * 1000 ), extra.c_str(), double( x ), double( y ), name.c_str(), net( left ), net( right ) );
    return text;
}

std::string board_with( const std::string& content, const std::string& version = "20221018" ) {
    return "(kicad_pcb (version " + version + ") (generator test)\n  (general (thickness 1.6))\n  (paper \"A4\")\n"
        "  (layers (0 \"F.Cu\" signal) (31 \"B.Cu\" signal) (37 \"F.SilkS\" user) (44 \"Edge.Cuts\" user) (47 \"F.CrtYd\" user) (49 \"F.Fab\" user))\n"
        "  (net 0 \"\")\n  (net 1 \"GND\")\n  (net 2 \"/A\")\n  (net 3 \"/B\")" + content +
        "\n  (gr_rect (start 0 0) (end 60 40) (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\"))\n)\n";
}

int open_in( const DeskPointer& desk ) { return int( desk->copper().airwires().size() ); }

bool contains( const std::string& text, const std::string& what ) { return text.find( what ) != std::string::npos; }

void test_tracks() {
    const std::string start = board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 15, 20, 1, 3 ) + part_of( "R3", 40, 15, 2, 3 ) );
    give( { { NAME, start } } );
    Project project;
    const auto desk = desk_of( start );
    EXPECT( desk->faults().errors == 3 && open_in( desk ) == 3 );
    BoardEdit edit( project, NAME, desk );
    const int front = desk->board().layer( "F.Cu" ), back = desk->board().layer( "B.Cu" );

    // Straight down, from the middle of one pad to the next.
    std::vector<Point> way;
    const auto grip = grip_at( *desk, { 10.3f, 10.2f }, 1, 1 );
    EXPECT( grip.kind == Grip::Kind::Pad && grip.net == 1 && grip.at.x == 10 && grip.at.y == 10 );
    EXPECT( edit.draw_track( { 1, grip.at, { 10, 20 }, front, 0.4f }, way ).empty() );
    EXPECT( way.size() == 2 && open_in( edit.desk() ) == 2 );
    EXPECT( contains( edit.desk()->text(), "(segment (start 10 10) (end 10 20) (width 0.4) (layer \"F.Cu\") (net 1) (tstamp " ) );

    // One corner of 45 degrees.
    EXPECT( edit.draw_track( { 2, { 20, 10 }, { 35, 15 }, front, 0.4f }, way ).empty() );
    EXPECT( way.size() == 3 && open_in( edit.desk() ) == 1 );
    EXPECT( edit.draw_track( { 3, { 20, 20 }, { 45, 15 }, back, 0.4f }, way ).empty() );
    EXPECT( open_in( edit.desk() ) == 0 && edit.desk()->faults().faults.empty() );

    // Each step goes back to exactly the same text.
    for ( int i = 0; i < 3; ++i ) EXPECT( !project.undo( NAME ).empty() );
    EXPECT( text_of( project, NAME ) == start && !project.changed( NAME ) && !project.can_undo( NAME ) && !project.can_undo() );
    for ( int i = 0; i < 3; ++i ) EXPECT( project.redo( NAME ) );
    EXPECT( text_of( project, NAME ) == edit.desk()->text() );

    // Refused: another net, no net, too thin, outside.
    const auto before = edit.desk();
    EXPECT( contains( edit.draw_track( { 1, { 10, 10 }, { 20, 10 }, front, 0.4f }, way ), "a track of /A" ) );
    EXPECT( contains( edit.draw_track( { 1, { 10, 10 }, { 35, 15 }, back, 0.4f }, way ), "pad 1 of R3" ) );
    EXPECT( !edit.draw_track( { 0, { 30, 30 }, { 32, 30 }, front, 0.4f }, way ).empty() );
    EXPECT( contains( edit.draw_track( { 1, { 10, 10 }, { 10, 5 }, front, 0.1f }, way ), "wider" ) );
    EXPECT( contains( edit.draw_track( { 1, { 10, 10 }, { 10, 0.2f }, front, 0.4f }, way ), "edge" ) );
    EXPECT( edit.desk() == before && text_of( project, NAME ) == before->text() );

    // Around: the straight way from R1 to R3 is closed by the track of GND.
    EXPECT( edit.draw_track( { 3, { 20, 20 }, { 5, 10 }, front, 0.4f }, way ).empty() || !way.empty() );
}

void test_around() {
    // A wall between two pads, with a gap at one side.
    const std::string start = board_with( part_of( "R1", 15, 20, 1, 2 ) + part_of( "R2", 45, 20, 2, 3 ) +
        "\n  (segment (start 30 5) (end 30 38) (width 1) (layer \"F.Cu\") (net 1) (tstamp 1))" );
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( start ) );
    std::vector<Point> way;
    const int front = edit.desk()->board().layer( "F.Cu" );
    EXPECT( edit.draw_track( { 2, { 20, 20 }, { 40, 20 }, front, 0.5f }, way ).empty() );
    EXPECT( way.size() >= 4 && way.size() <= 8 && open_in( edit.desk() ) == 1 );
    float top = 40;
    for ( const auto& p : way ) top = std::min( top, p.y );
    EXPECT( top < 4.2f && top > 3.5f ); // Close around the end of the wall.
    for ( size_t i = 1; i < way.size(); ++i ) {
        const float dx = std::fabs( way[i].x - way[i - 1].x ), dy = std::fabs( way[i].y - way[i - 1].y );
        EXPECT( dx < 1e-3f || dy < 1e-3f || std::fabs( dx - dy ) < 2e-3f );
    }

    // Closed on both sides: refused, and it says by what.
    const std::string shut = replaced( start, "(start 30 5)", "(start 30 0.8)" );
    const std::string closed = replaced( shut, "(end 30 38)", "(end 30 39.2)" );
    give( { { NAME, closed } } );
    Project other;
    BoardEdit none( other, NAME, desk_of( closed ) );
    EXPECT( contains( none.draw_track( { 2, { 20, 20 }, { 40, 20 }, front, 0.5f }, way ), "a track of GND" ) );

    // With vias it goes below.
    EXPECT( none.draw_track( { 2, { 20, 20 }, { 27, 20 }, front, 0.5f }, way ).empty() );
    EXPECT( none.place_via( 2, { 27, 20 } ).empty() );
    EXPECT( contains( none.desk()->text(), "(via (at 27 20) (size 0.6) (drill 0.3) (layers \"F.Cu\" \"B.Cu\") (net 2) (tstamp " ) );
    EXPECT( contains( none.place_via( 2, { 30, 20 } ), "belongs" ) && contains( none.place_via( 2, { 25, 25 } ), "belongs" ) );
    EXPECT( contains( none.place_via( 2, { 20.7f, 20 } ), "a hole" ) );
    EXPECT( none.draw_track( { 2, { 27, 20 }, { 40, 20 }, none.desk()->board().layer( "B.Cu" ), 0.5f }, way ).empty() );
    EXPECT( open_in( none.desk() ) == 1 ); // The wall itself.
    EXPECT( none.remove_via( 0 ).empty() && open_in( none.desk() ) == 2 );
}

// The rules of a project with one more class, for the nets that fit (pattern).
Rules rules_with( const std::string& pattern, const char* clearance = "2.0" ) {
    std::string escaped;
    for ( const char c : pattern ) escaped += c == '\\' ? std::string( "\\\\" ) : std::string( 1, c );
    Rules rules;
    EXPECT( rules.load( "{\"net_settings\": {\"classes\": [{\"name\": \"Default\", \"clearance\": 0.2, \"track_width\": 0.25, \"diff_pair_gap\": 0.25, \"via_diameter\": 0.6, \"via_drill\": 0.3},"
        "{\"name\": \"Far\", \"clearance\": " + std::string( clearance ) + ", \"track_width\": 0.25, \"priority\": 0}], \"netclass_patterns\": [{\"netclass\": \"Far\", \"pattern\": \"" + escaped + "\"}]}}" ) );
    return rules;
}

// Each line is what KiCad 10 itself does with the pattern.
void test_patterns() {
    const char* const names[] = { "/V1", "/V3", "/V12", "/xV1", "/v1", "/x{slash}y", "/xzy", "GND", "/A.B", "/A+B", "/AAB", "Net-(R1-Pad1)", "/\xce\xa9" "1", "/V(1)" };
    const struct {
        const char* pattern;
        std::vector<int> fits;
    } known[] = { { "/V[12]", { 0 } }, { "/V1|/V3", { 0, 1, 2 } }, { "V1", {} }, { "/V.", { 0, 1 } }, { ".*V1", { 0, 3 } }, { "/x{slash}y", { 5 } }, { "/x/y", {} }, { "/x*y", { 5, 6 } }, { "/x.*y", { 5, 6 } },
        { "/x.{7}y", {} }, { "/A.B", { 8, 9, 10 } }, { "/A+B", { 9, 10 } }, { "/A\\.B", { 8 } }, { "/V*", { 0, 1, 2, 13 } }, { "/V[1", {} }, { "^/V1", { 0 } }, { "/V1$|ND", { 0 } }, { "/\xce\xa9*", { 12 } },
        { "/V(1)", { 0, 13 } }, { "/V\\(1\\)", { 13 } }, { "/V\\d", { 0, 1 } }, { "Net-*", { 11 } }, { "*V1", { 0, 3 } }, { "/(V1|V3)", { 0, 1 } }, { "/V1?", { 0, 2 } }, { "GND|/V1", { 0, 7 } }, { "?ND", { 7 } }, { "", {} }, { "(", {} } };
    for ( const auto& k : known ) {
        const Rules rules = rules_with( k.pattern );
        for ( int i = 0; i < int( std::size( names ) ); ++i )
            expect( ( rules.of( names[i] ).clearance > 1 ) == ( std::find( k.fits.begin(), k.fits.end(), i ) != k.fits.end() ), ( std::string( k.pattern ) + " and " + names[i] ).c_str(), __LINE__ );
        expect( rules.strange().empty(), k.pattern, __LINE__ );
    }
    // What is not followed is told, and no pattern takes long.
    for ( const char* pattern : { "(?i)gnd", "[[:alpha:]]ND", "(a)\\1" } ) {
        const Rules rules = rules_with( pattern );
        rules.of( "GND" );
        expect( !rules.strange().empty(), pattern, __LINE__ );
    }
    EXPECT( rules_with( "(a*)*(a*)*(a*)*b" ).of( std::string( 3000, 'a' ) ).clearance < 1 );
    rules_with( std::string( 300, '(' ) ).of( "GND" );
    // A via gets enough copper around its hole, also when its class forgot that.
    Rules ring;
    ring.ring = 0.25f;
    EXPECT( ring.of( "GND" ).via >= ring.of( "GND" ).drill + 0.5f );
}

// Places that are not free although no other net is there.
void test_not_there() {
    const auto way_past = [&]( const std::string& extra, const Rules& rules ) {
        const std::string start = board_with( part_of( "R1", 10, 10, 1, 2 ) + part_of( "R2", 45, 10, 2, 1 ) + extra );
        give( { { NAME, start } } );
        Project project;
        const auto desk = desk_of( start, rules );
        BoardEdit edit( project, NAME, desk );
        std::vector<Point> way;
        EXPECT( edit.draw_track( { 2, { 15, 10 }, { 40, 10 }, desk->board().layer( "F.Cu" ), 0.4f }, way ).empty() );
        float least = 1e9f; // From the middle of the track to (27.5, 10).
        for ( size_t i = 1; i < way.size(); ++i ) least = std::min( least, Copper::distance( { way[i - 1], way[i], 0, 0, 0 }, { { 27.5f, 10 }, { 27.5f, 10 }, 0, 0, 0 } ) );
        return least - 0.2f;
    };
    const std::string loose = "\n  (footprint \"T:H\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000999) (at 27.5 10)\n    (pad \"1\" ";
    // Copper without a net keeps the distance of the class.
    EXPECT( way_past( loose + "smd circle (at 0 0) (size 1 1) (layers \"F.Cu\")))", rules_with( "/A" ) ) >= 2.5f - 0.001f );
    // A hole without copper can ask for more by itself.
    EXPECT( way_past( loose + "np_thru_hole circle (at 0 0) (size 1 1) (drill 1) (layers \"*.Cu\") (clearance 1.5)))", {} ) >= 2 - 0.001f );
    // No copper wanted, and letters in copper.
    const std::string bar = "\n  (zone (net 0) (net_name \"\") (layers \"F&B.Cu\") (tstamp 11111111-0000-4000-8000-000000000998) (hatch edge 0.5) (keepout (tracks not_allowed) (vias not_allowed) (pads allowed) (copperpour allowed) (footprints allowed))"
        " (polygon (pts (xy 26 8) (xy 29 8) (xy 29 12) (xy 26 12))))";
    EXPECT( way_past( bar, {} ) >= 2 - 0.001f );
    EXPECT( way_past( "\n  (gr_text \"ABC\" (at 27.5 10) (layer \"F.Cu\") (effects (font (size 2 2) (thickness 0.3))))", {} ) >= 1 );
    const auto crossing = desk_of( board_with( part_of( "R1", 10, 10, 1, 2 ) + bar + "\n  (segment (start 15 10) (end 40 10) (width 0.3) (layer \"F.Cu\") (net 2))" ) );
    EXPECT( std::any_of( crossing->faults().faults.begin(), crossing->faults().faults.end(), []( const auto& f ) { return f.rule == BoardRule::Barred && f.error; } ) );

    // A part beside the board, and one that is locked with its group.
    const auto desk = desk_of( board_with( part_of( "R1", 10, 10, 1, 2 ) + part_of( "R2", 80, 10, 2, 1 ) + "\n  (group \"\" locked (id 11111111-0000-4000-8000-000000000997) (members 11111111-0000-4000-8000-000000010100))" ) );
    EXPECT( std::count_if( desk->faults().faults.begin(), desk->faults().faults.end(), []( const auto& f ) { return f.rule == BoardRule::Outside && f.detail == "R2"; } ) == 1 );
    EXPECT( desk->board().parts[0].locked && !desk->board().parts[1].locked );
}

// A move that KiCad would not like is refused, whatever was wrong already.
void test_refused_moves() {
    const auto moved = []( const std::string& start, int part, Point by ) {
        give( { { NAME, start } } );
        Project project;
        const auto desk = desk_of( start );
        BoardEdit edit( project, NAME, desk );
        const auto error = edit.move_part( part, by );
        EXPECT( error.empty() == ( edit.desk() != desk ) );
        return error;
    };
    // Places without pads, or without parts. The room of a part counts, not only its copper.
    const auto keep = []( const char* pads, const char* parts ) {
        return std::string( "\n  (zone (net 0) (net_name \"\") (layers \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000996) (hatch edge 0.5) (keepout (tracks allowed) (vias allowed) (pads " ) + pads
            + ") (copperpour allowed) (footprints " + parts + ")) (polygon (pts (xy 1 20) (xy 59 20) (xy 59 30) (xy 1 30))))";
    };
    const std::string one = part_of( "R1", 15, 10, 1, 2 );
    EXPECT( contains( moved( board_with( one + keep( "not_allowed", "allowed" ) ), 0, { 0, 15 } ), "stay free: pad " ) );
    EXPECT( moved( board_with( one + keep( "not_allowed", "allowed" ) ), 0, { 0, 9.1f } ).empty() );
    EXPECT( contains( moved( board_with( one + keep( "allowed", "not_allowed" ) ), 0, { 0, 9.1f } ), "stay free: R1" ) );
    EXPECT( moved( board_with( one + keep( "allowed", "not_allowed" ) ), 0, { 0, 8.9f } ).empty() );
    EXPECT( moved( board_with( one + keep( "allowed", "allowed" ) ), 0, { 0, 15 } ).empty() );

    // A pin that comes up inside a part on the other side.
    std::string below = "\n  (footprint \"T:P\" (layer \"B.Cu\") (tstamp 11111111-0000-4000-8000-000000000995) (at 40 30)\n    (fp_text reference \"J1\" (at 0 0) (layer \"F.Fab\"))\n"
        "    (pad \"1\" thru_hole circle (at 0 0) (size 1.6 1.6) (drill 0.8) (layers \"*.Cu\") (net 3 \"/B\")))";
    EXPECT( contains( moved( board_with( one + below ), 0, { 25, 20 } ), "in another part: J1 and R1" ) );

    // Two in one row, with their sides on one line: 12 apart they touch, closer is too close.
    const std::string row = part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 45, 10, 2, 1 );
    EXPECT( contains( moved( board_with( row ), 0, { 18.25f, 0 } ), "in each other's way: R1 and R2" ) );
    EXPECT( moved( board_with( row ), 0, { 17.75f, 0 } ).empty() );

    // Half beside the board.
    EXPECT( contains( moved( board_with( one ), 0, { -10.5f, 0 } ), "R1" ) );

    // More faults than the list can hold do not hide a new one.
    std::string many;
    for ( int i = 0; i < 2500; ++i ) many += "\n  (segment (start 30 " + std::to_string( 20 + i * 0.001 ) + ") (end 31 " + std::to_string( 20 + i * 0.001 ) + ") (width 0.05) (layer \"F.Cu\") (net 1))";
    const auto full = board_with( one + part_of( "R2", 45, 35, 2, 1 ) + many );
    EXPECT( desk_of( full )->faults().left_out > 0 );
    EXPECT( moved( full, 0, { 0, -2 } ).empty() );
    EXPECT( contains( moved( full, 0, { 30, 25 } ), "Two" ) );
}

// A figure of copper joins two nets on purpose, and only those.
void test_ties() {
    const auto tie = []( const char* net ) {
        return board_with( std::string( "\n  (footprint \"T:N\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000993) (at 15 10)\n"
            "    (net_tie_pad_groups \"1,2\")\n    (fp_poly (pts (xy -1 -0.3) (xy 1 -0.3) (xy 1 0.3) (xy -1 0.3)) (stroke (width 0) (type solid)) (fill solid) (layer \"F.Cu\"))\n"
            "    (pad \"1\" smd rect (at -1 0) (size 1 1) (layers \"F.Cu\") (net 1 \"GND\"))\n    (pad \"2\" smd rect (at 1 0) (size 1 1) (layers \"F.Cu\") (net 2 \"/A\")))"
            "\n  (segment (start 15 5) (end 15 15) (width 0.2) (layer \"F.Cu\") (net " ) + net + "))" );
    };
    const auto shorts = []( const std::string& text ) {
        const auto desk = desk_of( text );
        const auto& all = desk->faults().faults;
        return std::count_if( all.begin(), all.end(), []( const auto& f ) { return f.rule == BoardRule::Short; } );
    };
    // One without nets, and a second group that this figure does not belong to.
    auto bare = tie( "0" );
    for ( const char* net : { " (net 1 \"GND\")", " (net 2 \"/A\")" } ) bare.erase( bare.rfind( net ), std::string( net ).size() );
    EXPECT( shorts( bare ) == 0 );
    auto two = tie( "3" );
    two.replace( two.find( "\"1,2\"" ), 5, "\"1,2\" \"3,4\"" );
    two.insert( two.find( "    (pad \"1\"" ), "    (pad \"3\" smd rect (at -1 6) (size 1 1) (layers \"F.Cu\") (net 3 \"/B\"))\n" );
    EXPECT( shorts( two ) == 1 );
    EXPECT( shorts( tie( "1" ) ) == 0 && shorts( tie( "2" ) ) == 0 && shorts( tie( "3" ) ) == 1 );
}

// Copper through the edge is wrong, also where the project asks for no room.
void test_edge() {
    Rules rules;
    EXPECT( rules.load( "{\"board\":{\"design_settings\":{\"rules\":{\"min_copper_edge_clearance\":0,\"min_clearance\":0}}},\"net_settings\":{\"classes\":[{\"name\":\"Default\",\"clearance\":0}]}}" ) );
    const auto edges = [&]( const char* type, const char* extra, float y ) {
        const auto text = board_with( "\n  (footprint \"T:E\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000992) (at 30 " + std::to_string( y ) + ")\n    (pad \"1\" " + type + " rect (at 0 0) (size 2 3) " + extra + " (layers \"F.Cu\")))" );
        const auto near = [&]( const Rules& r ) {
            const auto desk = desk_of( text, r );
            const auto& all = desk->faults().faults;
            return std::any_of( all.begin(), all.end(), []( const auto& f ) { return f.rule == BoardRule::EdgeNear; } );
        };
        return std::pair( near( {} ), near( rules ) );
    };
    EXPECT( edges( "smd", "", 0 ) == std::pair( true, true ) );
    EXPECT( edges( "smd", "", 0.2f ) == std::pair( true, true ) );
    EXPECT( edges( "smd", "", 1.6f ) == std::pair( true, false ) );
    EXPECT( edges( "smd", "", 2.1f ) == std::pair( false, false ) );
    // Made for the edge.
    EXPECT( edges( "connect", "", 0 ) == std::pair( false, false ) );
    EXPECT( edges( "thru_hole", "(drill 0.8) (property pad_prop_castellated)", 0 ) == std::pair( false, false ) );
}

// Half holes on the edge: a track goes through the edge in the middle of one.
void test_castellated() {
    for ( const char* way : { "", "\n  (segment (start 0 20) (end 20 20) (width 0.3) (layer \"F.Cu\") (net 2))", "\n  (segment (start 0.45 20) (end 20 20) (width 0.3) (layer \"F.Cu\") (net 2))" } ) {
        const std::string start = board_with( std::string( "\n  (footprint \"T:M\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000991) (at 0 20)\n"
            "    (pad \"1\" thru_hole rect (at 0 0) (size 1.6 1) (drill 0.6) (property pad_prop_castellated) (layers \"*.Cu\") (net 2 \"/A\")))" ) + part_of( "R1", 25, 20, 2, 1 ) + way );
        give( { { NAME, start } } );
        const auto desk = desk_of( start );
        const auto edges = [&]( const DeskPointer& d ) {
            const auto& all = d->faults().faults;
            return std::count_if( all.begin(), all.end(), []( const auto& f ) { return f.rule == BoardRule::EdgeNear; } );
        };
        EXPECT( edges( desk ) == ( std::string( way ).find( "0.45" ) != std::string::npos ) );
        if ( *way ) continue;
        for ( const float y : { 20.0f, 32.0f } ) {
            Project project;
            BoardEdit edit( project, NAME, desk );
            if ( y != 20 ) EXPECT( edit.move_part( 1, { 0, y - 20 } ).empty() );
            std::vector<Point> points;
            EXPECT( edit.draw_track( { 2, { 0, 20 }, { 20, y }, 0, 0.3f }, points ).empty() && open_in( edit.desk() ) == 0 && !edges( edit.desk() ) );
        }
    }
}

// Only there: a slot further on is as dangerous as ever.
void test_slot() {
    const std::string start = board_with( "\n  (footprint \"T:M\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000991) (at 0 20)\n"
        "    (pad \"1\" thru_hole rect (at 0 0) (size 1.6 1) (drill 0.6) (property pad_prop_castellated) (layers \"*.Cu\") (net 2 \"/A\")))"
        "\n  (gr_rect (start 9 15) (end 11 25) (stroke (width 0.1) (type solid)) (fill none) (layer \"Edge.Cuts\"))" + part_of( "R1", 25, 20, 2, 1 ) );
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( start ) );
    std::vector<Point> points;
    EXPECT( edit.draw_track( { 2, { 0, 20 }, { 20, 20 }, 0, 0.3f }, points ).empty() && points.size() > 2 && open_in( edit.desk() ) == 0 );
    const auto edit_desk = edit.desk();
    for ( const auto& f : edit_desk->faults().faults ) EXPECT( f.rule != BoardRule::EdgeNear );
    const auto straight = desk_of( start.substr( 0, start.rfind( ')' ) ) + "  (segment (start 0 20) (end 20 20) (width 0.3) (layer \"F.Cu\") (net 2)))\n" );
    const auto& all = straight->faults().faults;
    EXPECT( std::any_of( all.begin(), all.end(), []( const auto& f ) { return f.rule == BoardRule::EdgeNear; } ) );
}

// KiCad 5 has the user's names of the layers in the file, and the classes.
void test_old_board() {
    const std::string start = "(kicad_pcb (version 20171130) (host pcbnew 5.1.9)\n  (general (thickness 1.6))\n"
        "  (layers (0 Top signal) (1 GND power) (31 Bottom signal) (44 Edge.Cuts user))\n  (setup (trace_min 0.3) (via_min_size 0.7) (via_min_drill 0.35))\n"
        "  (net 0 \"\") (net 1 GND) (net 2 /A) (net 3 /B)\n"
        "  (net_class Default \"\" (clearance 0.2) (trace_width 0.35) (via_dia 0.8) (via_drill 0.4) (add_net GND) (add_net /B))\n"
        "  (net_class Wide \"\" (clearance 0.6) (trace_width 0.7) (via_dia 1) (via_drill 0.5) (add_net /A))\n"
        "  (module T:R (layer Top) (tedit 5A1) (tstamp 5B1) (at 10 10) (fp_text reference R1 (at 0 0) (layer F.Fab)) (pad 1 smd rect (at 0 0) (size 1 1) (layers Top) (net 2 /A)))\n"
        "  (module T:R (layer Top) (tedit 5A1) (tstamp 5B2) (at 30 10) (fp_text reference R2 (at 0 0) (layer F.Fab)) (pad 1 smd rect (at 0 0) (size 1 1) (layers Top) (net 2 /A)))\n"
        "  (module T:R (layer Top) (tedit 5A1) (tstamp 5B3) (at 20 20) (fp_text reference R3 (at 0 0) (layer F.Fab)) (pad 1 smd rect (at 0 0) (size 1 1) (layers Top) (net 3 /B)))\n"
        "  (gr_line (start 0 0) (end 40 0) (layer Edge.Cuts) (width 0.1)) (gr_line (start 40 0) (end 40 30) (layer Edge.Cuts) (width 0.1))\n"
        "  (gr_line (start 40 30) (end 0 30) (layer Edge.Cuts) (width 0.1)) (gr_line (start 0 30) (end 0 0) (layer Edge.Cuts) (width 0.1)))\n";
    give( { { NAME, start } } );
    Project project;
    const auto desk = desk_of( start );
    const auto& board = desk->board();
    EXPECT( board.copper == 3 && board.layer( "F.Cu" ) == 0 && board.layer( "Top" ) == 0 && board.layer( "In1.Cu" ) == 1 && board.layer( "B.Cu" ) == 2 && board.layers[1].title == "GND" );
    EXPECT( desk->rules().track == 0.3f && desk->rules().of( "/A" ).clearance == 0.6f && desk->rules().of( "/B" ).track == 0.35f && desk->rules().of( "GND" ).via == 0.8f );
    EXPECT( open_in( desk ) == 1 );
    BoardEdit edit( project, NAME, desk );
    std::vector<Point> way;
    EXPECT( edit.draw_track( { 2, { 10, 10 }, { 30, 10 }, 0, 0.7f }, way ).empty() && open_in( edit.desk() ) == 0 );
    EXPECT( edit.place_via( 2, { 20, 10 } ).empty() );
    EXPECT( contains( edit.desk()->text(), "(layer \"Top\") (net 2)" ) && contains( edit.desk()->text(), "(layers \"Top\" \"Bottom\")" ) );
    // Half a millimetre from /A is enough for another net, but not for this class.
    EXPECT( !edit.move_part( 2, { 0, -8.65f } ).empty() && edit.move_part( 2, { 0, -8.4f } ).empty() );
}

// Round corners are as near as they really are.
void test_round() {
    for ( const float gap : { 0.1985f, 0.2005f } ) {
        const float slant = std::sqrt( 0.5f ), away = 0.25f + gap + 0.125f, x = 20.5f + 0.25f + away * slant, y = 20.5f + 0.25f + away * slant;
        char text[900];
        std::snprintf( text, sizeof( text ), "\n  (footprint \"T:R\" (layer \"F.Cu\") (tstamp 11111111-0000-4000-8000-000000000994) (at 20 20)\n    (pad \"1\" smd roundrect (at 0.25 0.25) (size 1.5 1.5) (layers \"F.Cu\") (roundrect_rratio 0.16666667) (net 1 \"GND\")))"
            "\n  (segment (start %.5f %.5f) (end %.5f %.5f) (width 0.25) (layer \"F.Cu\") (net 2))", double( x - slant ), double( y + slant ), double( x + slant ), double( y - slant ) );
        const auto desk = desk_of( board_with( text ) );
        const auto near = std::count_if( desk->faults().faults.begin(), desk->faults().faults.end(), []( const auto& f ) { return f.rule == BoardRule::Near; } );
        EXPECT( near == ( gap < 0.2f ) );
    }
}

// All connections at once. Nothing may be wrong afterwards but what stayed open.
void test_auto() {
    const auto draw = [&]( const std::string& start, float width, float thin, int least, float seconds = 20, int variant = 0 ) {
        const auto desk = desk_of( start );
        const int before = open_in( desk ), errors = desk->faults().errors;
        AutoRoute route( desk, width, thin, variant );
        EXPECT( route.total() + route.skipped() == before );
        for ( int turn = 0; route.go_on( 0.02f ) && route.spent() < seconds; ++turn ) EXPECT( route.made() <= route.total() );
        route.stop();
        EXPECT( route.made() >= least );
        give( { { NAME, start } } );
        Project project;
        BoardEdit edit( project, NAME, desk );
        if ( !route.made() ) return edit.desk();
        const auto error = edit.draw_all( route.tracks(), route.vias() );
        expect( error.empty(), error.c_str(), __LINE__ );
        EXPECT( open_in( edit.desk() ) == before - route.made() );
        EXPECT( edit.desk()->faults().errors == errors - route.made() );
        for ( const auto& f : edit.desk()->faults().faults ) EXPECT( f.rule != BoardRule::LooseEnd );
        project.undo( NAME );
        EXPECT( text_of( project, NAME ) == start );
        return edit.desk();
    };
    // Two nets that cross on one side.
    draw( board_with( part_of( "R1", 15, 10, 2, 3 ) + part_of( "R2", 15, 25, 3, 2 ) ), 0.5f, 0.25f, 2 );
    // Nothing to do, and something that cannot be done.
    draw( board_with( part_of( "R1", 15, 10, 0, 1 ) ), 0.5f, 0.25f, 0 );
    std::string wall;
    for ( const char* layer : { "F.Cu", "B.Cu" } ) wall += "\n  (segment (start 30 -1) (end 30 41) (width 0.5) (layer \"" + std::string( layer ) + "\") (net 1))";
    EXPECT( open_in( draw( board_with( part_of( "R1", 15, 10, 0, 2 ) + part_of( "R2", 45, 10, 2, 0 ) + wall ), 0.5f, 0.25f, 0 ) ) == 2 );
    // The board of the example without its tracks: all 16, whatever the width.
    std::string text = example_file( "lights.kicad_pcb" );
    Tree tree;
    tree.parse( text );
    std::vector<std::pair<size_t, size_t>> cut;
    for ( Node n = tree.root().first(); n; n = n.next() )
        if ( n.name() == "segment" || n.name() == "arc" || n.name() == "via" || n.name() == "zone" ) cut.push_back( { n.position(), n.end() } );
    for ( ; !cut.empty(); cut.pop_back() ) text.erase( cut.back().first, cut.back().second - cut.back().first );
    for ( const float width : { 0.25f, 0.5f, 0.8f } ) EXPECT( open_in( draw( text, width, width, 16 ) ) == 0 );
    // Parts at random, many of them in each other's way.
    std::mt19937 dice( 9 );
    int open = 0, all = 0;
    for ( int board = 0; board < 12; ++board ) {
        std::string parts;
        for ( int i = 0; i < 15; ++i ) parts += part_of( "R" + std::to_string( i ), 8 + float( i % 3 ) * 20 + float( dice() % 5 ), 4 + float( i / 3 ) * 7 + float( dice() % 4 ), int( dice() % 4 ), int( dice() % 4 ) );
        const auto start = desk_of( board_with( parts ) );
        all += open_in( start ), open += open_in( draw( board_with( parts ), 0.5f, 0.25f, 0 ) );
    }
    EXPECT( open * 20 <= all );
    // Other ways to go about it keep the same promises.
    int more = 0, total = 0;
    for ( int variant = 1; variant <= 12; ++variant ) {
        std::string parts;
        for ( int i = 0; i < 12; ++i ) parts += part_of( "R" + std::to_string( i ), 8 + float( i % 3 ) * 20 + float( dice() % 5 ), 4 + float( i / 3 ) * 8 + float( dice() % 4 ), int( dice() % 4 ), int( dice() % 4 ) );
        const auto start = desk_of( board_with( parts ) );
        total += open_in( start ), more += open_in( draw( board_with( parts ), 0.5f, 0.25f, 0, 20, variant ) );
        EXPECT( open_in( draw( text, 0.5f, 0.25f, 16, 20, variant ) ) == 0 );
    }
    EXPECT( more * 15 <= total );
    std::printf( "All at once: %d of %d connections drawn\n", all - open, all );
}

// Auto once more: its own tracks go, those of the user stay.
void test_auto_again() {
    const auto of_auto = []( const DeskPointer& desk ) { return std::count_if( desk->board().tracks.begin(), desk->board().tracks.end(), []( const auto& t ) { return t.automatic; } ); };
    const std::string own = "(segment (start 20 10) (end 35 10) (width 0.5) (layer \"F.Cu\") (net 2) (tstamp 11111111-0000-4000-8000-0000000000aa))";
    const std::string start = board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 40, 10, 2, 3 ) + part_of( "R3", 15, 30, 3, 1 ) + part_of( "R4", 40, 30, 1, 3 ) + "\n  " + own );
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( start ) );
    EXPECT( !BoardEdit::without_auto( *edit.desk() ) );
    const auto draw = [&]( const DeskPointer& bare, int variant ) {
        AutoRoute route( bare ? bare : edit.desk(), 0.5f, 0.25f, variant );
        while ( route.go_on( 1 ) ) {}
        EXPECT( route.made() == route.total() );
        const auto error = edit.draw_all( route.tracks(), route.vias(), bare.get() );
        expect( error.empty(), error.c_str(), __LINE__ );
        EXPECT( open_in( edit.desk() ) == 0 && edit.desk()->faults().errors == 0 && contains( edit.desk()->text(), own ) );
        EXPECT( of_auto( edit.desk() ) == int( edit.desk()->board().tracks.size() ) - 1 );
    };
    draw( nullptr, 0 );
    std::set<std::string> texts;
    for ( int variant = 1; variant < 6; ++variant ) {
        const std::string before = edit.desk()->text();
        const auto bare = BoardEdit::without_auto( *edit.desk() );
        EXPECT( bare && bare->board().tracks.size() == 1 && bare->board().vias.empty() && open_in( bare ) == open_in( desk_of( start ) ) );
        if ( !bare ) return;
        draw( bare, variant );
        texts.insert( edit.desk()->text() );
        if ( variant < 5 ) continue;
        // One step back is the drawing before.
        project.undo( NAME );
        EXPECT( text_of( project, NAME ) == before );
        project.redo( NAME );
        EXPECT( text_of( project, NAME ) == edit.desk()->text() );
    }
    // A part that moves takes them along as they are: the one of the user stays its own.
    EXPECT( edit.move_part( 0, { -2, 3 } ).empty() );
    const auto bare = BoardEdit::without_auto( *edit.desk() );
    EXPECT( of_auto( edit.desk() ) > 0 && bare && !bare->board().tracks.empty() && bare->board().tracks.size() < edit.desk()->board().tracks.size() );
    for ( const auto& t : bare->board().tracks ) EXPECT( t.net == 2 && !t.automatic );
    // What is locked in KiCad stays, whoever drew it.
    std::string locked = edit.desk()->text();
    const size_t mark = locked.find( BY_AUTO );
    const size_t item = locked.rfind( "(segment ", mark );
    EXPECT( mark != locked.npos && item != locked.npos );
    locked.insert( item + 9, "locked " );
    const auto fixed = BoardEdit::without_auto( *desk_of( locked ) );
    EXPECT( fixed && of_auto( fixed ) == 1 );
}

// Pressing Auto brings its tracks back, so they never hold a part. Those of the user do.
void test_auto_gives_way() {
    const auto start = []( const char* mark ) {
        const std::string wall = std::string( "\n  (segment (start 5 20) (end 55 20) (width 0.5) (layer \"F.Cu\") (net 3) (tstamp 11111111-0000-" ) + mark + "-8000-000000000001))";
        return board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 40, 32, 3, 3 ) + wall );
    };
    for ( const bool automatic : { true, false } ) {
        const std::string marked = start( automatic ? "8a07" : "4000" );
        give( { { NAME, marked } } );
        Project project;
        BoardEdit edit( project, NAME, desk_of( marked ) );
        EXPECT( edit.desk()->board().tracks[0].automatic == automatic );
        const auto error = edit.move_part( 0, { 0, 10 } );
        EXPECT( error.empty() == automatic && edit.desk()->board().tracks.empty() == automatic );
        EXPECT( contains( edit.remark(), "Press Auto" ) == automatic );
        if ( !automatic ) continue;
        project.undo( NAME );
        EXPECT( text_of( project, NAME ) == marked );
    }

    // A track by hand on that part comes along, also when Auto had to give way.
    const std::string by_hand = "\n  (segment (start 20 10) (end 35 10) (width 0.5) (layer \"F.Cu\") (net 2) (tstamp 11111111-0000-4000-8000-0000000000aa))";
    const std::string far = "\n  (segment (start 5 38) (end 25 38) (width 0.5) (layer \"F.Cu\") (net 1) (tstamp 11111111-0000-8a07-8000-000000000002))";
    const std::string wall = "\n  (segment (start 5 20) (end 28 20) (width 0.5) (layer \"F.Cu\") (net 3) (tstamp 11111111-0000-8a07-8000-000000000001))";
    const auto text = board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R3", 40, 10, 2, 3 ) + by_hand + wall + far );
    give( { { NAME, text } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( text ) );
    EXPECT( edit.move_part( 0, { 0, 10 } ).empty() && contains( edit.remark(), "Press Auto" ) );
    int own = 0, automatic = 0;
    for ( const auto& t : edit.desk()->board().tracks ) ++( t.automatic ? automatic : own );
    EXPECT( own > 0 && automatic == 1 && !contains( edit.remark(), "open again" ) );
}

// Two boards in one project: each has its own steps back, and a change only goes
// into the text that it was made for.
void test_two_boards() {
    const std::string one = board_with( part_of( "R1", 15, 10, 1, 2 ) ), two = board_with( part_of( "R2", 15, 10, 1, 2 ) );
    give( { { NAME, one }, { "two.kicad_pcb", two } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( one ) ), other( project, "two.kicad_pcb", desk_of( two ) );
    EXPECT( edit.move_part( 0, { 3, 3 } ).empty() && !project.can_undo( "two.kicad_pcb" ) );
    EXPECT( project.undo( "two.kicad_pcb" ).empty() && !project.redo( "two.kicad_pcb" ) && text_of( project, NAME ) != one );
    EXPECT( other.move_part( 0, { 1, 1 } ).empty() );
    EXPECT( contains( project.undo( NAME ), "R1" ) && text_of( project, NAME ) == one && text_of( project, "two.kicad_pcb" ) != two );
    EXPECT( project.can_redo( NAME ) && !project.can_redo( "two.kicad_pcb" ) );

    BoardEdit stale( project, NAME, desk_of( two ) );
    EXPECT( contains( stale.move_part( 0, { 1, 1 } ), "open it again" ) && text_of( project, NAME ) == one );
}

void test_moving() {
    const std::string tracks = "\n  (segment (start 20 10) (end 28 10) (width 0.4) (layer \"F.Cu\") (net 2) (tstamp a1))"
        "\n  (segment (start 28 10) (end 33 15) (width 0.4) (layer \"F.Cu\") (net 2) (tstamp a2))"
        "\n  (segment (start 33 15) (end 35 15) (width 0.4) (layer \"F.Cu\") (net 2) (tstamp a3))";
    const std::string start = board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 40, 15, 2, 3 ) + part_of( "R3", 15, 30, 3, 1 ) + tracks );
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk_of( start ) );
    EXPECT( open_in( edit.desk() ) == 2 );
    EXPECT( run_of( *edit.desk(), 1 ).tracks.size() == 3 );

    EXPECT( edit.move_part( 0, { 3, 5.5f } ).empty() );
    EXPECT( contains( edit.desk()->text(), "(at 18 15.5)" ) && open_in( edit.desk() ) == 2 && edit.remark().empty() );
    EXPECT( edit.desk()->board().parts[0].at.x == 18 );

    // Turned four times it is the same again, apart from its tracks.
    const auto was = edit.desk()->board();
    EXPECT( edit.turn_part( 0 ).empty() && edit.desk()->board().parts[0].angle == 90 );
    EXPECT( contains( edit.desk()->text(), "(at 18 15.5 90)" ) && contains( edit.desk()->text(), "(at 0 2 90 unlocked)" ) && contains( edit.desk()->text(), "(at -5 0 90)" ) );
    EXPECT( std::fabs( edit.desk()->board().pads[0].at.x - 18 ) < 1e-3f && std::fabs( edit.desk()->board().pads[0].at.y - 20.5f ) < 1e-3f );
    EXPECT( open_in( edit.desk() ) == 2 );
    for ( int i = 0; i < 3; ++i ) EXPECT( edit.turn_part( 0 ).empty() );
    for ( size_t i = 0; i < was.pads.size(); ++i ) EXPECT( std::hypot( was.pads[i].at.x - edit.desk()->board().pads[i].at.x, was.pads[i].at.y - edit.desk()->board().pads[i].at.y ) < 1e-3f );
    EXPECT( open_in( edit.desk() ) == 2 );

    // On top of another part, or over the edge.
    EXPECT( contains( edit.move_part( 0, { 0, 14 } ), "R1 and R3" ) );
    EXPECT( contains( edit.move_part( 0, { -13, 0 } ), "edge" ) );
    while ( project.can_undo( NAME ) ) project.undo( NAME );
    EXPECT( text_of( project, NAME ) == start );

    // What KiCad locked stays.
    const std::string locked = replaced( start, "(footprint \"T:R\" (layer \"F.Cu\")", "(footprint \"T:R\" locked (layer \"F.Cu\")" );
    give( { { NAME, locked } } );
    Project fixed;
    BoardEdit still( fixed, NAME, desk_of( locked ) );
    EXPECT( contains( still.move_part( 0, { 1, 0 } ), "locked" ) && contains( still.turn_part( 0 ), "locked" ) );

    // A whole run goes at once.
    give( { { NAME, start } } );
    Project third;
    BoardEdit run( third, NAME, desk_of( start ) );
    EXPECT( run.remove_run( 2 ).empty() && run.desk()->board().tracks.empty() && open_in( run.desk() ) == 3 );
    EXPECT( run.desk()->text() == board_with( part_of( "R1", 15, 10, 1, 2 ) + part_of( "R2", 40, 15, 2, 3 ) + part_of( "R3", 15, 30, 3, 1 ) ) );

    // The size of the board.
    Box box;
    EXPECT( BoardEdit::rectangle( *run.desk(), box ) && box.width() == 60 && box.height() == 40 );
    EXPECT( run.resize( 50, 35.5f ).empty() && contains( run.desk()->text(), "(start 0 0) (end 50 35.5)" ) );
    EXPECT( contains( run.resize( 30, 35 ), "R2" ) );
    EXPECT( contains( run.resize( 45.5f, 35 ), "edge" ) );
    EXPECT( !run.resize( 2, 2 ).empty() && !run.resize( NAN, 20 ).empty() && !run.resize( 20, 1e30f ).empty() );
}

// Every change keeps the promises that the program makes. Returns the number of steps done.
int at_random( BoardEdit& edit, Project& project, unsigned seed, int steps, int& refused, std::map<std::string, int>& reasons ) {
    std::mt19937 dice( seed );
    const auto roll = [&]( size_t n ) { return n ? int( dice() % n ) : 0; };
    int done = 0;
    for ( int step = 0; step < steps; ++step ) {
        const auto before = edit.desk();
        const auto& board = before->board();
        const auto wires = before->copper().airwires();
        std::string error;
        const int what = roll( 10 );
        bool connects = false;
        if ( what < 4 && !wires.empty() ) {
            const auto& w = wires[size_t( roll( wires.size() ) )];
            const auto &c = before->copper();
            int layer = -1;
            for ( size_t i = 0; i < board.layers.size(); ++i )
                if ( c.bit( int( i ) ) & w.from & w.to ) layer = int( i );
            if ( layer < 0 ) continue;
            std::vector<Point> way;
            error = edit.draw_track( { w.net, w.a, w.b, layer, c.classes[size_t( w.net )].track }, way );
            connects = error.empty();
        } else if ( what < 7 && !board.parts.empty() ) {
            const int part = roll( board.parts.size() );
            error = what == 6 ? edit.turn_part( part ) : edit.move_part( part, { float( roll( 21 ) - 10 ) / 2, float( roll( 21 ) - 10 ) / 2 } );
            EXPECT( !error.empty() || !edit.remark().empty() || edit.desk()->copper().airwires().size() <= wires.size() + 1 || board.areas );
        } else if ( what == 7 && !board.tracks.empty() ) error = edit.remove_run( roll( board.tracks.size() ) );
        else if ( what == 8 && !board.vias.empty() ) error = edit.remove_via( roll( board.vias.size() ) );
        else if ( what == 9 && !board.tracks.empty() ) {
            const auto& t = board.tracks[size_t( roll( board.tracks.size() ) )];
            error = edit.place_via( t.net, roll( 2 ) ? t.a : t.b );
        } else if ( what == 8 && step % 7 == 0 && !board.parts.empty() ) error = edit.remove_part( roll( board.parts.size() ) );
        else continue;

        if ( !error.empty() ) {
            ++refused;
            ++reasons[error.substr( 0, error.find( ':' ) ).substr( 0, 30 )];
            EXPECT( edit.desk() == before );
            continue;
        }
        ++done;
        if ( connects ) EXPECT( edit.desk()->copper().airwires().size() < wires.size() );
        EXPECT( text_of( project, NAME ) == edit.desk()->text() );
        const auto after = edit.desk()->text();
        project.undo( NAME );
        EXPECT( text_of( project, NAME ) == before->text() );
        project.redo( NAME );
        EXPECT( text_of( project, NAME ) == after );
    }
    return done;
}

void test_at_random() {
    int done = 0, refused = 0;
    std::map<std::string, int> reasons;
    for ( unsigned seed = 1; seed <= 12; ++seed ) {
        std::mt19937 dice( seed );
        std::string content;
        for ( int i = 0; i < 8; ++i ) content += part_of( "R" + std::to_string( i + 1 ), 10 + float( i % 3 ) * 18, 6 + float( i / 3 ) * 9, 1 + int( dice() % 3 ), 1 + int( dice() % 3 ) );
        const auto start = board_with( content, seed % 2 ? "20221018" : "20240108" );
        give( { { NAME, start } } );
        Project project;
        BoardEdit edit( project, NAME, desk_of( start ) );
        done += at_random( edit, project, seed, 40, refused, reasons );
        while ( project.can_undo( NAME ) ) project.undo( NAME );
        EXPECT( text_of( project, NAME ) == start );
    }
    EXPECT( done > 100 );
    std::printf( "Boards at random: %d steps done, %d refused\n", done, refused );
}

} // namespace


// Changes a board at random, so that KiCad can judge the result.
int edit_board( const char* file, const char* project_file, unsigned seed, int steps, const std::filesystem::path& out ) {
    const auto start = content_of( file );
    Rules rules;
    rules.load( content_of( project_file ) );
    const auto desk = desk_of( start, rules );
    if ( !desk ) return 1;
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk );
    int refused = 0;
    std::map<std::string, int> reasons;
    const int done = at_random( edit, project, seed, steps, refused, reasons );
    std::ofstream( out, std::ios::binary ) << edit.desk()->text();
    std::printf( "%d steps done, %d refused\n", done, refused );
    for ( const auto& [reason, number] : reasons ) std::printf( "  %d %s\n", number, reason.c_str() );
    return 0;
}

int auto_board( const char* file, const char* project_file, float seconds, const std::filesystem::path& out, int variants ) {
    // Without the tracks that it has, so that there is something to do.
    std::string start = content_of( file );
    Tree tree;
    if ( tree.parse( start ) ) return 1;
    std::vector<std::pair<size_t, size_t>> cut;
    for ( Node n = tree.root().first(); n; n = n.next() )
        if ( n.name() == "segment" || n.name() == "arc" || n.name() == "via" || ( n.name() == "zone" && !n.find( "keepout" ) ) ) cut.push_back( { n.position(), n.end() } );
    for ( ; !cut.empty(); cut.pop_back() ) start.erase( cut.back().first, cut.back().second - cut.back().first );
    Rules rules;
    rules.load( content_of( project_file ) );
    const auto desk = desk_of( start, rules );
    if ( !desk ) return 1;
    AutoRoute route( desk, 0.5f, 0.25f );
    while ( seconds > 0 && route.go_on( 0.1f ) && route.spent() < seconds ) {} // Without time: only the tracks go.
    route.stop();
    give( { { NAME, start } } );
    Project project;
    BoardEdit edit( project, NAME, desk );
    std::string error = route.made() ? edit.draw_all( route.tracks(), route.vias() ) : "";
    // Again and again in another way, each in the place of the one before.
    for ( int variant = 1; variant <= variants && error.empty() && route.made(); ++variant ) {
        const auto bare = BoardEdit::without_auto( *edit.desk() );
        if ( !bare ) return std::printf( "nothing of its own\n" ), 1;
        AutoRoute next( bare, 0.5f, 0.25f, variant );
        while ( next.go_on( 0.1f ) && next.spent() < seconds ) {}
        next.stop();
        if ( !next.made() ) continue;
        error = edit.draw_all( next.tracks(), next.vias(), bare.get() );
        if ( variant < variants && error.empty() ) continue;
        std::ofstream( out, std::ios::binary ) << edit.desk()->text();
        std::printf( "%d of %d connections in variant %d, %.1f s. %s\n", next.made(), next.total() + next.skipped(), variant, double( next.spent() ), error.c_str() );
        return error.empty() ? 0 : 1;
    }
    std::ofstream( out, std::ios::binary ) << edit.desk()->text();
    std::printf( "%d of %d connections, %zu tracks, %zu vias, %.1f s. %s\n", route.made(), route.total() + route.skipped(), route.tracks().size(), route.vias().size(), double( route.spent() ), error.c_str() );
    return error.empty() ? 0 : 1;
}

int make_board_of( const std::string& first, const std::filesystem::path& out ) {
    Project project;
    Schematic top;
    if ( top.load( text_of( project, first ) ) ) return 1;
    const auto netlist = netlist_of( project, { first, "/" + top.uuid } );
    if ( !netlist.problem.empty() ) return std::printf( "problem %s\n", netlist.problem.c_str() ), 2;
    std::string remark;
    const auto text = make_board( netlist, remark );
    std::ofstream( out, std::ios::binary ) << text;
    const auto desk = desk_of( text );
    if ( !desk ) return 1;
    std::printf( "%zu parts, %.0f x %.0f mm, %d errors, %d warnings, %zu open. %s\n", netlist.parts.size(), double( desk->board().size.width() ), double( desk->board().size.height() ), desk->faults().errors, desk->faults().warnings,
        desk->copper().airwires().size(), remark.c_str() );
    const auto again = follow_schematic( *desk, netlist );
    if ( again.needed() || !again.extra.empty() ) return std::printf( "not the same: %d parts, %d changed, %d nets, %zu extra\n", again.added, again.changed, again.nets, again.extra.size() ), 1;
    return 0;
}

void test_board_edit() {
    test_tracks();
    test_around();
    test_patterns();
    test_not_there();
    test_refused_moves();
    test_ties();
    test_edge();
    test_castellated();
    test_slot();
    test_old_board();
    test_round();
    test_auto();
    test_auto_again();
    test_auto_gives_way();
    test_two_boards();
    test_moving();
    test_at_random();
}
