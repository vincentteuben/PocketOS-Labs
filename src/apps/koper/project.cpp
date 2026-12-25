//
//  PocketOS Labs - RIZZISTA - changes in a project
//

// Includes
#include "project.h"

#include <algorithm>
#include <memory>
#include <set>

namespace pocketos::koper {

namespace {

constexpr size_t MAX_VISITS = 2000; // Sheets in one project, repeated ones counted each time.
constexpr size_t MAX_DEPTH = 32;
constexpr size_t MAX_PARTS = 100000; // Counted in the same way. The largest KiCad demo has 5,000.
constexpr size_t MAX_REMARK_NAMES = 4;

// One part at one place in the project.
struct Use {
    std::string file;
    std::string path;
    int index = 0;
    Node symbol;
    std::string reference;
};

bool letter( char c ) { return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ); }
bool digit( char c ) { return c >= '0' && c <= '9'; }

// KiCad numbers parts itself, so a name needs letters first and a number last.
bool good_name( const std::string& name ) {
    if ( name.size() < 2 || !letter( name.front() ) ) return false;
    if ( !digit( name.back() ) && name.back() != '?' ) return false;
    return std::all_of( name.begin(), name.end() - 1,
        []( char c ) { return letter( c ) || digit( c ) || c == '_' || c == '-' || c == '+' || c == '.'; } );
}

bool has_number( const std::string& name ) { return !name.empty() && name.back() != '?'; }

std::string escaped( const std::string& text ) {
    std::string result;
    for ( const char c : text ) {
        if ( c == '"' || c == '\\' ) result += '\\';
        result += c;
    }
    return result;
}

Node property( Node symbol, std::string_view name ) {
    for ( Node p = symbol.first(); p; p = p.next() )
        if ( p.name() == "property" && p.word( 1 ) == name ) return p;
    return {};
}

// Walks from the first sheet to all sheets below it.
class Walk {
public:
    explicit Walk( const Project& project ) : project_( project ) {}

    void visit( const Place& place, size_t depth = 0 ) {
        if ( !problem.empty() ) return;
        if ( std::find( above_.begin(), above_.end(), place.file ) != above_.end() ) {
            problem = place.file + " contains itself, so nothing can change";
            return;
        }
        if ( depth >= MAX_DEPTH || ++visits_ > MAX_VISITS ) {
            problem = TOO_LARGE;
            return;
        }

        const Tree* tree = open( place.file );
        if ( !tree ) {
            complete = false;
            return;
        }
        if ( !depth ) uses_ = read_uses( tree->root() );

        above_.push_back( place.file );
        int index = 0;
        for ( Node item = tree->root().first(); item; item = item.next() ) {
            if ( item.name() == "symbol" ) {
                if ( uses.size() == MAX_PARTS ) {
                    problem = TOO_LARGE;
                    return;
                }
                uses.push_back( { place.file, place.path, index++, item, placed( item, place.path, uses_ ).reference } );
            } else if ( item.name() == "sheet" ) {
                std::string file;
                for ( Node p = item.first(); p; p = p.next() )
                    if ( is_sheet_file( p ) ) file = base_name( std::string( p.word( 2 ) ) );
                visit( { file,
                    place.path + "/" + std::string( item.find( "uuid" ).word( 1 ) ) }, depth + 1 );
            }
        }
        above_.pop_back();
    }

    const Tree* open( const std::string& file ) {
        const auto known = trees_.find( file );
        if ( known != trees_.end() ) return known->second.get();

        std::string content;
        auto tree = std::make_unique<Tree>();
        if ( !project_.read( file, content ) || tree->parse( std::move( content ) ) ) tree.reset();
        return ( trees_[file] = std::move( tree ) ).get();
    }

    std::vector<Use> uses;
    bool complete = true;  // False when a sheet is not among the opened files.
    std::string problem;   // Why this project cannot be followed to its end.

private:
    static constexpr const char* TOO_LARGE = "This project is too large to change here";

    const Project& project_;
    std::map<std::string, std::unique_ptr<Tree>> trees_;
    Uses uses_;
    std::vector<std::string> above_; // The files from the first sheet to this one.
    size_t visits_ = 0;
};

} // namespace


std::string base_name( const std::string& path ) {
    const size_t slash = path.find_last_of( "/\\" );
    return slash == std::string::npos ? path : path.substr( slash + 1 );
}

void Project::offer( const std::string& name, std::string content ) {
    documents_[name] = { content, content };
}

bool Project::read( const std::string& name, std::string& content ) const {
    const auto known = documents_.find( name );
    if ( known == documents_.end() ) return read_project_file( name, content );
    content = known->second.current;
    return true;
}

std::string Project::closed( const std::string& first ) const {
    std::string content;
    Tree tree;
    if ( !read( first, content ) || tree.parse( std::move( content ) ) ) return first + " is not among the opened files";
    if ( !is_main_sheet( tree.root() ) ) return NOT_MAIN;

    // A sheet that was a project of its own once still looks like a main sheet.
    for ( const auto& name : project_files() ) {
        std::string text;
        if ( name == first || !read( name, text ) || text.find( first ) == std::string::npos ) continue;
        Tree other;
        if ( other.parse( std::move( text ) ) ) continue;
        for ( Node item = other.root().first(); item; item = item.next() )
            for ( Node p = item.name() == "sheet" ? item.first() : Node(); p; p = p.next() )
                if ( is_sheet_file( p ) && base_name( std::string( p.word( 2 ) ) ) == first )
                    return "This sheet is part of " + name + ", open that one";
    }
    return {};
}

std::string Project::change( const Place& first, const Place& here, const Symbol& part, int index, Field field,
    const std::string& text ) {
    remark_.clear();

    if ( part.power ) return "The name of a power sign makes its connection";
    if ( text.empty() ) return "It cannot be empty";
    if ( field == Field::Name && !good_name( text ) )
        return "A name starts with a letter and ends with a number, like R12";

    Walk walk( *this );
    const Tree* first_tree = walk.open( first.file );
    if ( !first_tree ) return first.file + " is not among the opened files";
    const Node first_root = first_tree->root();
    const auto reason = closed( first.file );
    if ( !reason.empty() ) return reason;
    walk.visit( first );
    if ( !walk.problem.empty() ) return walk.problem;

    const auto target = std::find_if( walk.uses.begin(), walk.uses.end(), [&]( const Use& use ) {
        return use.file == here.file && use.path == here.path && use.index == index;
    } );
    if ( target == walk.uses.end() ) return "The part is not in the file any more";

    // The units of one chip carry one name and one value. A repeated sheet has
    // one value for all its uses, and each of those can again have units on
    // other sheets, so for a value the group grows until nothing is added.
    const std::string old_name = target->reference;
    const bool several_units = part.units > 1 && has_number( old_name );
    using Key = std::pair<std::string, std::string>;
    std::map<Key, std::vector<const Use*>> chips;
    std::map<std::pair<std::string, int>, std::vector<const Use*>> drawings;
    const auto chip = []( const Use& use ) { return Key( use.reference, use.symbol.find( "lib_id" ).word( 1 ) ); };
    for ( const auto& use : walk.uses ) {
        if ( several_units && has_number( use.reference ) ) chips[chip( use )].push_back( &use );
        drawings[{ use.file, use.index }].push_back( &use );
    }

    std::vector<const Use*> group{ &*target };
    std::set<const Use*> known{ &*target };
    const auto join = [&]( const std::vector<const Use*>& others ) {
        for ( const Use* use : others )
            if ( known.insert( use ).second ) group.push_back( use );
    };
    for ( size_t i = 0; i < group.size(); ++i ) {
        const Use* use = group[i];
        if ( several_units && has_number( use->reference ) ) join( chips[chip( *use )] );
        if ( field == Field::Value ) join( drawings[{ use->file, use->index }] );
    }

    if ( field == Field::Name && has_number( text ) )
        for ( const auto& use : walk.uses )
            if ( use.reference == text && !known.count( &use ) ) return text + " is already in use";

    // The places in the text, sorted, each only once.
    std::map<std::string, std::map<size_t, Node>> spots;
    const auto spot = [&]( const std::string& file, Node node ) {
        if ( node ) spots[file][node.position()] = node;
    };

    std::set<std::string> others; // Projects that have their own name for this part.
    std::map<std::string, Node, std::less<>> table; // Of KiCad 6, in the first sheet.
    for ( Node path = first_root.find( "symbol_instances" ).first(); path; path = path.next() )
        if ( path.name() == "path" ) table[std::string( path.word( 1 ) )] = path;

    for ( const Use* use : group ) {
        const bool name = field == Field::Name;
        const Node stored = property( use->symbol, name ? "Reference" : "Value" ).at( 2 );
        const std::string old( stored.text() );
        bool found = false;
        bool elsewhere = false;
        const std::string own_root = first.path + "/";

        for ( Node project = use->symbol.find( "instances" ).first(); project; project = project.next() )
            for ( Node path = project.first(); path; path = path.next() ) {
                if ( path.name() != "path" ) continue;
                if ( !name ) {
                    if ( path.find( "value" ).at( 1 ).text() == old ) spot( use->file, path.find( "value" ).at( 1 ) );
                } else if ( path.word( 1 ) == use->path ) {
                    spot( use->file, path.find( "reference" ).at( 1 ) );
                    found = true;
                } else {
                    const std::string place = std::string( path.word( 1 ) ) + "/";
                    if ( place.compare( 0, own_root.size(), own_root ) ) others.insert( std::string( project.word( 1 ) ) );
                    elsewhere = true;
                }
            }

        const auto entry = table.find( use_key( use->path, use->symbol ) );
        if ( entry != table.end() ) {
            const Node node = entry->second.find( name ? "reference" : "value" ).at( 1 );
            if ( name || node.text() == old ) spot( first.file, node );
            found = true;
        }

        // Guessing would give the name to another use of this sheet.
        if ( name && !found && ( elsewhere || drawings[{ use->file, use->index }].size() > 1 ) )
            return "The project has no name for this place, save it in KiCad first";

        // Another use of a repeated sheet can be the one that is stored here.
        if ( !name || !found || old == old_name ) spot( use->file, stored );
        if ( !stored ) return "This part has no such text in the file";
    }

    Step step;
    std::map<std::string, Document> next;
    for ( const auto& [file, nodes] : spots ) {
        Document document;
        const auto open = documents_.find( file );
        if ( open != documents_.end() ) document = open->second;
        else if ( read_project_file( file, document.stored ) ) document.current = document.stored;
        else return file + " is not among the opened files";

        // From the end to the start, so earlier places stay where they are.
        auto& content = document.current;
        for ( auto it = nodes.rbegin(); it != nodes.rend(); ++it ) {
            const auto [at, node] = *it;
            size_t end = at;
            if ( node.quoted() ) {
                while ( end < content.size() && content[end] != '"' ) end += content[end] == '\\' ? 2 : 1;
            } else {
                end += node.text().size();
            }
            if ( end > content.size() ) return "The file does not have the expected form";

            const std::string after = node.quoted() ? escaped( text ) : '"' + escaped( text ) + '"';
            step.splices.push_back( { file, at, content.substr( at, end - at ), after } );
            content.replace( at, end - at, after );
        }

        // Never keep a text that we cannot read ourselves.
        Tree tree;
        if ( tree.parse( content ) || tree.size() != walk.open( file )->size() )
            return "The file does not have the expected form";
        next[file] = std::move( document );
    }

    const std::string old_text = field == Field::Name ? old_name : part.stored_value;
    step.description = field == Field::Name ? text + " is called " + old_name + " again"
                                            : old_name + " is " + old_text + " again";
    for ( auto& [file, document] : next ) documents_[file] = std::move( document );
    steps_.push_back( std::move( step ) );

    // Be open about what changed outside the picture.
    if ( field == Field::Value ) {
        std::set<std::string> also;
        for ( const Use* use : group )
            if ( use->reference != old_name ) also.insert( use->reference );
        size_t number = 0;
        for ( const auto& name : also ) {
            if ( number++ == MAX_REMARK_NAMES ) {
                remark_ += " and " + std::to_string( also.size() - MAX_REMARK_NAMES ) + " more";
                break;
            }
            remark_ += ( remark_.empty() ? "Same sheet, so also changed: " : ", " ) + name;
        }
    }
    if ( field == Field::Name && !walk.complete ) remark_ = "Not all sheets are open, " + text + " can be in use there";
    if ( field == Field::Name && !others.empty() ) {
        if ( !remark_.empty() ) remark_ += ". ";
        remark_ += "Project " + *others.begin() + ( others.size() > 1 ? " and others keep" : " keeps" ) + " its own name for this part";
    }
    if ( several_units && !walk.complete ) {
        if ( !remark_.empty() ) remark_ += ". ";
        remark_ += "Other units can be in sheets that are not open";
    }
    return {};
}

std::string Project::undo() {
    if ( steps_.empty() ) return {};

    const Step step = std::move( steps_.back() );
    steps_.pop_back();
    remark_.clear();
    for ( auto it = step.splices.rbegin(); it != step.splices.rend(); ++it )
        documents_[it->file].current.replace( it->at, it->after.size(), it->before );
    return step.description;
}

bool Project::changed( const std::string& name ) const {
    const auto known = documents_.find( name );
    return known != documents_.end() && known->second.current != known->second.stored;
}

std::vector<ProjectFile> Project::unsaved() const {
    std::vector<ProjectFile> files;
    for ( const auto& [name, document] : documents_ )
        if ( document.current != document.stored ) files.push_back( { name, document.current } );
    return files;
}

void Project::saved( const std::vector<ProjectFile>& files ) {
    for ( const auto& file : files ) {
        const auto known = documents_.find( file.name );
        if ( known != documents_.end() ) known->second.stored = file.content;
    }
}

} // namespace pocketos::koper
