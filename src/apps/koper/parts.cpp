//
//  PocketOS Labs - RIZZISTA - our own parts
//

// Includes
#include "parts.h"

#include <sstream>

namespace pocketos::koper {

// Millimetres, y points up. Shapes, each ending with a semicolon:
//   R x y x y    rectangle       P x y x y ...    line through points
//   C x y r      circle          A x y x y x y    arc: start, middle, end
//   F x y ...    filled area     T x y word       letter
// Pins: number name type x y angle length. The angle points into the part.
const std::vector<PartDrawing>& part_drawings() {
    static const std::vector<PartDrawing> PARTS = {
        { "R", "Resistor", "R", "1k", false, false, "R -1.016 -2.54 1.016 2.54;",
            "1 ~ passive 0 3.81 270 1.27; 2 ~ passive 0 -3.81 90 1.27;" },
        { "R_Potentiometer", "Potentiometer", "RV", "10k", false, false,
            "R -1.016 -2.54 1.016 2.54; P 2.54 0 1.27 0; F 1.143 0 2.286 0.508 2.286 -0.508;",
            "1 ~ passive 0 3.81 270 1.27; 2 ~ passive 3.81 0 180 1.27; 3 ~ passive 0 -3.81 90 1.27;" },
        { "C", "Capacitor", "C", "100n", false, false, "P -2.032 0.762 2.032 0.762; P -2.032 -0.762 2.032 -0.762;",
            "1 ~ passive 0 3.81 270 3.048; 2 ~ passive 0 -3.81 90 3.048;" },
        { "C_Polarized", "Electrolytic capacitor", "C", "10u", false, false,
            "R -2.286 0.508 2.286 1.016; F -2.286 -1.016 2.286 -1.016 2.286 -0.508 -2.286 -0.508; "
            "P -1.778 2.286 -0.762 2.286; P -1.27 1.778 -1.27 2.794;",
            "1 ~ passive 0 3.81 270 2.794; 2 ~ passive 0 -3.81 90 2.794;" },
        { "L", "Coil", "L", "10m", false, false,
            "A 0 2.54 0.635 1.905 0 1.27; A 0 1.27 0.635 0.635 0 0; A 0 0 0.635 -0.635 0 -1.27; A 0 -1.27 0.635 -1.905 0 -2.54;",
            "1 ~ passive 0 3.81 270 1.27; 2 ~ passive 0 -3.81 90 1.27;" },
        { "D", "Diode", "D", "1N4007", false, false, "F -1.27 1.27 1.27 1.27 0 -1.27; P -1.27 -1.27 1.27 -1.27;",
            "1 K passive 0 -3.81 90 2.54; 2 A passive 0 3.81 270 2.54;" },
        { "D_Zener", "Zener diode", "D", "5V1", false, false,
            "F -1.27 1.27 1.27 1.27 0 -1.27; P -1.778 -1.778 -1.27 -1.27 1.27 -1.27 1.778 -0.762;",
            "1 K passive 0 -3.81 90 2.54; 2 A passive 0 3.81 270 2.54;" },
        { "LED", "Light emitting diode", "D", "red", false, false,
            "F -1.27 1.27 1.27 1.27 0 -1.27; P -1.27 -1.27 1.27 -1.27; P 1.778 0.508 3.302 -0.508; "
            "P 2.54 -0.508 3.302 -0.508 3.048 0.254; P 1.778 -0.762 3.302 -1.778; P 2.54 -1.778 3.302 -1.778 3.048 -1.016;",
            "1 K passive 0 -3.81 90 2.54; 2 A passive 0 3.81 270 2.54;" },
        { "Bridge", "Bridge rectifier", "D", "B40C1500", false, false,
            "P 0 5.08 5.08 0 0 -5.08 -5.08 0 0 5.08; F -1.27 1.27 -1.27 -1.27 1.27 0; P 1.27 1.27 1.27 -1.27; "
            "P -2.54 0 2.54 0; T 3.556 0 +; T -3.556 0 -;",
            "1 + passive 7.62 0 180 2.54; 2 - passive -7.62 0 0 2.54; 3 ~ passive 0 7.62 270 2.54; 4 ~ passive 0 -7.62 90 2.54;" },
        { "Q_NPN", "Transistor NPN", "Q", "BC547", false, false,
            "C 1.27 0 2.8194; P 0 1.905 0 -1.905; P 0 0.635 2.54 2.54; P 0 -0.635 2.54 -2.54; "
            "F 1.27 -1.778 1.778 -1.27 2.286 -2.286;",
            "1 C passive 2.54 5.08 270 2.54; 2 B input -5.08 0 0 5.08; 3 E passive 2.54 -5.08 90 2.54;" },
        { "Q_PNP", "Transistor PNP", "Q", "BC557", false, false,
            "C 1.27 0 2.8194; P 0 1.905 0 -1.905; P 0 0.635 2.54 2.54; P 0 -0.635 2.54 -2.54; "
            "F 0.889 -1.27 1.905 -1.524 1.397 -2.032;",
            "1 C passive 2.54 5.08 270 2.54; 2 B input -5.08 0 0 5.08; 3 E passive 2.54 -5.08 90 2.54;" },
        { "Q_NMOS", "MOSFET N channel", "Q", "IRLZ44N", false, false,
            "C 1.651 0 2.8194; P 0.254 1.905 0.254 -1.905; P 0.762 2.286 0.762 1.27; P 0.762 0.508 0.762 -0.508; "
            "P 0.762 -1.27 0.762 -2.286; P 0.762 1.778 2.54 1.778 2.54 2.54; P 0.762 -1.778 2.54 -1.778 2.54 -2.54; "
            "P 0.762 0 2.54 0 2.54 -1.778; F 1.016 0 2.032 0.381 2.032 -0.381;",
            "1 G input -5.08 0 0 5.334; 2 D passive 2.54 5.08 270 2.54; 3 S passive 2.54 -5.08 90 2.54;" },
        { "Q_PMOS", "MOSFET P channel", "Q", "IRF9540N", false, false,
            "C 1.651 0 2.8194; P 0.254 1.905 0.254 -1.905; P 0.762 2.286 0.762 1.27; P 0.762 0.508 0.762 -0.508; "
            "P 0.762 -1.27 0.762 -2.286; P 0.762 1.778 2.54 1.778 2.54 2.54; P 0.762 -1.778 2.54 -1.778 2.54 -2.54; "
            "P 0.762 0 2.54 0 2.54 -1.778; F 2.286 0 1.27 0.381 1.27 -0.381;",
            "1 G input -5.08 0 0 5.334; 2 D passive 2.54 5.08 270 2.54; 3 S passive 2.54 -5.08 90 2.54;" },
        { "OpAmp", "Operational amplifier", "U", "TL071", false, false,
            "P -5.08 5.08 5.08 0 -5.08 -5.08 -5.08 5.08; P -4.572 2.54 -3.048 2.54; P -3.81 3.302 -3.81 1.778; P -4.572 -2.54 -3.048 -2.54;",
            "2 - input -7.62 -2.54 0 2.54; 3 + input -7.62 2.54 0 2.54; 4 V- power_in -2.54 -7.62 90 3.81; "
            "6 ~ output 7.62 0 180 2.54; 7 V+ power_in -2.54 7.62 270 3.81;" },
        { "Regulator", "Voltage regulator", "U", "LM7805", false, true, "R -5.08 -5.08 5.08 2.54;",
            "1 IN power_in -7.62 0 0 2.54; 2 GND power_in 0 -7.62 90 2.54; 3 OUT power_out 7.62 0 180 2.54;" },
        { "Timer_555", "Timer 555", "U", "NE555", false, true, "R -7.62 -7.62 7.62 7.62;",
            "1 GND power_in 0 -10.16 90 2.54; 2 TR input -10.16 5.08 0 2.54; 3 Q output 10.16 5.08 180 2.54; "
            "4 R input -10.16 -5.08 0 2.54; 5 CV input -10.16 0 0 2.54; 6 THR input 10.16 -5.08 180 2.54; "
            "7 DIS input 10.16 0 180 2.54; 8 VCC power_in 0 10.16 270 2.54;" },
        { "Switch", "Switch", "SW", "Switch", false, false, "C 0 2.032 0.508; C 0 -2.032 0.508; P 0.254 -1.524 1.778 2.032;",
            "1 ~ passive 0 5.08 270 2.54; 2 ~ passive 0 -5.08 90 2.54;" },
        { "Button", "Push button", "SW", "Button", false, false,
            "C 0 2.032 0.508; C 0 -2.032 0.508; P 1.27 2.54 1.27 -2.54; P 1.27 0 3.048 0; P 3.048 1.016 3.048 -1.016;",
            "1 ~ passive 0 5.08 270 2.54; 2 ~ passive 0 -5.08 90 2.54;" },
        { "Fuse", "Fuse", "F", "1A", false, false, "R -0.762 -2.54 0.762 2.54; P 0 2.54 0 -2.54;",
            "1 ~ passive 0 3.81 270 1.27; 2 ~ passive 0 -3.81 90 1.27;" },
        { "Lamp", "Lamp", "LA", "Lamp", false, false, "C 0 0 2.54; P -1.796 -1.796 1.796 1.796; P -1.796 1.796 1.796 -1.796;",
            "1 ~ passive 0 5.08 270 2.54; 2 ~ passive 0 -5.08 90 2.54;" },
        { "Motor", "Motor", "M", "Motor", false, false, "C 0 0 2.54; T 0 0 M;",
            "1 + passive 0 5.08 270 2.54; 2 - passive 0 -5.08 90 2.54;" },
        { "Transformer", "Transformer", "T", "230V/12V", false, false,
            "A -2.54 5.08 -1.27 3.81 -2.54 2.54; A -2.54 2.54 -1.27 1.27 -2.54 0; A -2.54 0 -1.27 -1.27 -2.54 -2.54; A -2.54 -2.54 -1.27 -3.81 -2.54 -5.08; "
            "A 2.54 5.08 1.27 3.81 2.54 2.54; A 2.54 2.54 1.27 1.27 2.54 0; A 2.54 0 1.27 -1.27 2.54 -2.54; A 2.54 -2.54 1.27 -3.81 2.54 -5.08; "
            "P -0.381 5.08 -0.381 -5.08; P 0.381 5.08 0.381 -5.08;",
            "1 AA passive -5.08 5.08 0 2.54; 2 AB passive -5.08 -5.08 0 2.54; 3 SA passive 5.08 -5.08 180 2.54; 4 SB passive 5.08 5.08 180 2.54;" },
        { "Battery", "Battery", "BT", "9V", false, false,
            "P -2.032 1.524 2.032 1.524; P -1.016 0.508 1.016 0.508; P -2.032 -0.508 2.032 -0.508; P -1.016 -1.524 1.016 -1.524; "
            "P 0.762 3.048 1.778 3.048; P 1.27 3.556 1.27 2.54;",
            "1 + passive 0 5.08 270 3.556; 2 - passive 0 -5.08 90 3.556;" },
        { "Source_DC", "Voltage source, direct", "V", "5V", false, false,
            "C 0 0 2.54; P -0.508 1.27 0.508 1.27; P 0 0.762 0 1.778; P -0.508 -1.27 0.508 -1.27;",
            "1 + passive 0 5.08 270 2.54; 2 - passive 0 -5.08 90 2.54;" },
        { "Source_AC", "Voltage source, alternating", "V", "230V", false, false,
            "C 0 0 2.54; A -1.524 0 -0.762 0.762 0 0; A 0 0 0.762 -0.762 1.524 0;",
            "1 ~ passive 0 5.08 270 2.54; 2 ~ passive 0 -5.08 90 2.54;" },
        { "Terminal_2", "Terminal, 2 ways", "J", "Terminal", false, false,
            "R -2.54 -3.81 1.27 2.54; C 0 0 0.635; C 0 -2.54 0.635;",
            "1 1 passive 3.81 0 180 3.175; 2 2 passive 3.81 -2.54 180 3.175;" },
        { "Terminal_3", "Terminal, 3 ways", "J", "Terminal", false, false,
            "R -2.54 -3.81 1.27 3.81; C 0 2.54 0.635; C 0 0 0.635; C 0 -2.54 0.635;",
            "1 1 passive 3.81 2.54 180 3.175; 2 2 passive 3.81 0 180 3.175; 3 3 passive 3.81 -2.54 180 3.175;" },
        { "GND", "Ground", "#PWR", "GND", true, false, "P 0 0 0 -1.27 1.27 -1.27 0 -2.54 -1.27 -1.27 0 -1.27;",
            "1 GND power_in 0 0 270 0;" },
        { "+3V3", "Supply +3V3", "#PWR", "+3V3", true, false, "P -0.762 1.27 0 2.54 0.762 1.27; P 0 0 0 2.54;",
            "1 +3V3 power_in 0 0 90 0;" },
        { "+5V", "Supply +5V", "#PWR", "+5V", true, false, "P -0.762 1.27 0 2.54 0.762 1.27; P 0 0 0 2.54;",
            "1 +5V power_in 0 0 90 0;" },
        { "+12V", "Supply +12V", "#PWR", "+12V", true, false, "P -0.762 1.27 0 2.54 0.762 1.27; P 0 0 0 2.54;",
            "1 +12V power_in 0 0 90 0;" },
        { "+24V", "Supply +24V", "#PWR", "+24V", true, false, "P -0.762 1.27 0 2.54 0.762 1.27; P 0 0 0 2.54;",
            "1 +24V power_in 0 0 90 0;" },
        { "PWR_FLAG", "Power flag, where the power comes in", "#FLG", "PWR_FLAG", true, false, "P 0 0 0 3.81; F 0 3.81 2.032 3.175 0 2.54;",
            "1 pwr power_out 0 0 90 0;" },
    };
    return PARTS;
}

std::string library_text( const PartDrawing& part, int version ) {
    // KiCad 8 writes (hide yes) where older versions write hide.
    const bool newer = version >= 20231120;
    const std::string hide = newer ? " (hide yes)" : " hide";
    const std::string font = "(font (size 1.27 1.27))";
    const std::string line = "(stroke (width 0.254) (type default)";
    const std::string stroke = " " + line + ( version < 20220101 ? " (color 0 0 0 0))" : ")" );
    const std::string name = part.name;

    std::string out = std::string( "(symbol \"" ) + OWN_LIBRARY + name + "\"" + ( part.power ? " (power)" : "" ) +
        ( newer ? " (pin_numbers (hide yes))" : " (pin_numbers hide)" ) + " (pin_names (offset 1.016)" + ( part.words ? "" : hide ) + ")" +
        ( newer ? " (exclude_from_sim no)" : "" ) + " (in_bom yes) (on_board yes)\n";
    int number = 0;
    const auto property = [&]( const char* key, const std::string& value, bool hidden ) {
        out += std::string( "      (property \"" ) + key + "\" \"" + value + "\"" +
            ( version < 20220101 ? " (id " + std::to_string( number ) + ")" : "" ) + " (at 0 0 0) (effects " + font + ( hidden ? hide : "" ) + "))\n";
        ++number;
    };
    property( "Reference", part.prefix, part.power );
    property( "Value", part.value, false );
    property( "Footprint", "", true );
    property( "Datasheet", "", true );
    property( newer ? "Description" : "ki_description", part.title, true );

    out += "      (symbol \"" + name + "_0_1\"\n";
    std::istringstream shapes( part.shapes );
    for ( std::string item; std::getline( shapes, item, ';' ); ) {
        std::istringstream words( item );
        std::string kind, x, y, z, u, v, w;
        if ( !( words >> kind ) ) continue;
        const std::string none = " (fill (type none))";
        if ( kind == "R" ) {
            words >> x >> y >> z >> u;
            out += "        (rectangle (start " + x + " " + y + ") (end " + z + " " + u + ")" + stroke + none + ")\n";
        } else if ( kind == "C" ) {
            words >> x >> y >> z;
            out += "        (circle (center " + x + " " + y + ") (radius " + z + ")" + stroke + none + ")\n";
        } else if ( kind == "A" ) {
            words >> x >> y >> z >> u >> v >> w;
            out += "        (arc (start " + x + " " + y + ") (mid " + z + " " + u + ") (end " + v + " " + w + ")" + stroke + none + ")\n";
        } else if ( kind == "T" ) {
            words >> x >> y >> z;
            out += "        (text \"" + z + "\" (at " + x + " " + y + " 0) (effects " + font + "))\n";
        } else {
            std::string first, points;
            while ( words >> x >> y ) {
                const auto point = " (xy " + x + " " + y + ")";
                if ( first.empty() ) first = point;
                points += point;
            }
            if ( kind == "F" ) points += first;
            out += "        (polyline (pts" + points + ")" + stroke + ( kind == "F" ? " (fill (type outline))" : none ) + ")\n";
        }
    }
    out += "      )\n      (symbol \"" + name + "_1_1\"\n";

    std::istringstream pins( part.pins );
    for ( std::string item; std::getline( pins, item, ';' ); ) {
        std::istringstream words( item );
        std::string pin, label, type, x, y, angle, length;
        if ( !( words >> pin >> label >> type >> x >> y >> angle >> length ) ) continue;
        out += "        (pin " + type + " line (at " + x + " " + y + " " + angle + ") (length " + length + ") (name \"" + label + "\" (effects " +
            font + ")) (number \"" + pin + "\" (effects " + font + ")))\n";
    }
    return out + "      )\n    )";
}

} // namespace pocketos::koper
