#include "Song.h"

namespace pc
{
const std::vector<const char*> typeCategories { "Pop", "Hip-hop", "R&B and soul", "Electronic", "Rock", "Jazz and Latin", "Roots", "Film and game" };

// The tempo is only a suggestion on screen: the plugin always follows FL Studio's tempo.
const std::vector<SongType> songTypes
{
    // Pop
    { "Pop", "Pop anthem", 118, 0, "MMMMm", "pop", 0, 0, 1, plHeld, "x---x---x---x--- x-----x---x-x---", "R---R---R---R--- R-R-R-R-R-R-R-R-", 2, "aacuw", "ivpcvpcbco ivcvcbco",
        { "Concert Grand,Bright Vowel,String Orchestra", "Concert Grand,Steel Petals,Harp", "Finger Bass,Deep Current", "Bright Vowel,Celesta,Flute" } },
    { "Pop", "Ballad", 72, 0, "MMMm", "pop", 1, 0, 1, plHeld, "x-------x------- x---------------", "R------- R-------5-------", 2, "acbw", "ivcvcbco ivvcvcbo",
        { "Concert Grand,Tine Piano,String Orchestra", "Concert Grand,Harp,Felt Harp", "Upright Bass,Finger Bass", "Solo Cello,Flute,Choir Ooh" } },
    { "Pop", "Synth pop", 112, 0, "Mmmd", "pop", 0, 0, 1, plRhythm, "x-..x-..x-..x-.. x-x...x-x...x-x-", "R.R.R.R.R.R.R.R. R.8.R.8.R.8.R.8.", 4, "aacw", "ivcvcbcco ivpcvpco",
        { "Silk Swarm,Saw Stack,Halo Fifths", "Crystal Bell,Steel Petals,Glass Drops", "Deep Current,Finger Bass", "Crystal Bell,Bright Vowel" } },
    { "Pop", "Indie pop", 124, 0, "MMMx", "pop", 1, 0, 1, plRhythm, "x..x..x.x..x..x. x-..x-x-..x-x-..", "R-..R-R-..R-R-.. R---5---8---5---", 2, "abct", "ivcvcbco ivvcvcco",
        { "Steel Guitar,Tine Piano,Tonewheel Organ", "Jazz Guitar,Steel Guitar,Kalimba", "Finger Bass", "Vibraphone,Flute,Kalimba" } },
    // Hip-hop
    { "Hip-hop", "Trap", 140, 0, "mmmhp", "dark", 0, 0, 2, plHeld, "x--------------- x-------..x-----", "R---------..R--- R-----------R-R-", 4, "aarwd", "ivcvcbco icvcvco",
        { "Night Choir,Concert Grand,Ghost Ooh,Frost Strings", "Crystal Bell,Pizzicato Strings,Music Box,Pan Flute", "Deep Current", "Pan Flute,Crystal Bell,Shakuhachi" } },
    { "Hip-hop", "Drill", 142, 0, "mmhp", "dark", 0, 0, 2, plHeld, "x--------------- x-----..x-------", "R-----..R--R---- R---..R-----8---", 3, "arwp", "ivcvcco icvcvo",
        { "Concert Grand,Frost Strings,Choir Aah", "Pizzicato Strings,Concert Grand,Music Box", "Deep Current", "Solo Violin,Choir Ooh" } },
    { "Hip-hop", "Boom bap", 90, 0, "mmdd", "soul", 2, 0.45, 1, plRhythm, "x-----..x-..x--- x---..x-....x---", "R--R..R...R-..5- R-....R-R-..8-..", 4, "abrp", "ivcvcvo icvcvco",
        { "Tine Piano,Concert Grand,Brass Section", "Vibraphone,Jazz Guitar,Tine Piano", "Upright Bass,Finger Bass", "Trumpet,Flute,Tenor Sax" } },
    { "Hip-hop", "Lo-fi", 78, 0, "MMmd", "jazz", 3, 0.5, 1, plStrum, "x-------..x----- x-----x---------", "R-----..5------- R---------R-5---", 2, "abpc", "ivcvco icvco",
        { "Tine Piano,Nylon Guitar,Felt Harp", "Vibraphone,Nylon Guitar,Celesta", "Upright Bass", "Flute,Vibraphone,Clarinet" } },
    // R&B and soul
    { "R&B and soul", "Neo soul", 84, 0, "MMddm", "jazz", 3, 0.4, 0.5, plRhythm, "x-----.x-------- x---..x---x-----", "R--.R-..5-..8--- R-....R.R-3-5---", 4, "apbt", "ivcvcbco ivvcvco",
        { "Tine Piano,Jazz Guitar,Tonewheel Organ", "Jazz Guitar,Tine Piano,Vibraphone", "Finger Bass", "Tenor Sax,Solo Voice,Flute" } },
    { "R&B and soul", "Slow jam", 66, 2, "MMm", "jazz", 3, 0, 1, plStrum, "x-----x----- x-----------", "R---------5- R-----5-----", 2, "abcw", "ivcvcbco ivpcvpco",
        { "Tine Piano,Silk Swarm,Concert Grand", "Harp,Tine Piano,Celesta", "Finger Bass,Deep Current", "Solo Voice,Tenor Sax" } },
    { "R&B and soul", "Gospel", 76, 0, "MMMx", "gospel", 2, 0.4, 0.5, plRhythm, "x-------x---x--- x---x---x---x---", "R---3---5---8--- R-------5---R---", 2, "auwc", "ivcvcbcco ivvccco",
        { "Tonewheel Organ,Concert Grand,Choir Aah", "Concert Grand,Tonewheel Organ", "Finger Bass", "Choir Aah,Solo Voice" } },
    { "R&B and soul", "Funk", 104, 0, "ddxx", "vamp", 2, 0.15, 2, plRhythm, "x..x..x...x..x.. x.x...x..x..x...", "R..R..8.R.5..8.. R.R...5.8..R.R..", 4, "arpt", "ivcvcbsco ivvcsco",
        { "Jazz Guitar,Tonewheel Organ,Brass Section", "Jazz Guitar,Tine Piano", "Finger Bass", "Brass Section,Tenor Sax,Trumpet" } },
    // Electronic
    { "Electronic", "House", 124, 0, "mmdM", "club", 1, 0, 1, plRhythm, "..x-..x-..x-..x- x-.x-.x-.x-.x-..", "..R-..R-..R-..R- R-.R-.R-.R-.8-..", 4, "aacr", "ivdvdbdo ivdbddo",
        { "Tonewheel Organ,Concert Grand,Saw Stack", "Marimba,Glass Drops,Tine Piano", "Deep Current,Finger Bass", "Bright Vowel,Marimba" } },
    { "Electronic", "Deep house", 120, 0, "mmdd", "vamp", 3, 0.1, 1, plRhythm, "x..x...x..x..... ...x..x-...x..x-", "R...R..R....R.8. ..R-..R.R...5-..", 4, "abrp", "ivdvdbdo ivddbdo",
        { "Tine Piano,Silk Swarm,Tonewheel Organ", "Vibraphone,Kalimba,Tine Piano", "Deep Current", "Tenor Sax,Ghost Ooh" } },
    { "Electronic", "Trance", 138, 0, "mmmM", "club", 0, 0, 1, plHeld, "x.xx.xx.x.xx.xx. x-x-x-x-x-x-x-x-", "..RR..RR..RR..RR .RRR.RRR.RRR.RRR", 4, "aacrw", "ivpdbpdo ivpdbpddo",
        { "Saw Stack,Silk Swarm,Halo Fifths", "Steel Petals,Saw Stack,Crystal Bell", "Deep Current", "Saw Stack,Bright Vowel" } },
    { "Electronic", "Future bass", 150, 0, "MMMm", "pop", 2, 0, 1, plRhythm, "x--x--x-x--x--x- x---x-x---x-x-x-", "R--R--R-R--R--R- R---R-R---R-R-R-", 4, "aarw", "ivpdvpdbdo ivpdbpdo",
        { "Saw Stack,Silk Swarm,Bright Vowel", "Glass Drops,Kalimba,Crystal Bell", "Deep Current", "Bright Vowel,Ghost Ooh,Music Box" } },
    { "Electronic", "Drum and bass", 174, 0, "mmd", "dark", 2, 0, 2, plHeld, "x--------------- x-------x-------", "R-----..R-..5--- R---..R---..8---", 3, "awpr", "ivdvdbdo ivdbddo",
        { "Silk Swarm,Frost Strings,Glass Air", "Glass Drops,Harp,Vibraphone", "Deep Current,Rust Drone", "Ghost Ooh,Flute" } },
    { "Electronic", "Synthwave", 100, 0, "mmmM", "club", 0, 0, 1, plHeld, "x---x---x---x--- x-------x---x---", "RRRRRRRRRRRRRRRR R.R.R.R.R.R.R.8.", 4, "aacd", "ivcvcbsco ivcvcsco",
        { "Silk Swarm,Saw Stack,Halo Fifths", "Steel Petals,Crystal Bell,Glass Drops", "Deep Current,Finger Bass", "Saw Stack,Crystal Bell" } },
    { "Electronic", "Ambient", 70, 0, "MllMd", "float", 3, 0, 2, plHeld, "x---------------", "R---------------", 1, "abpt", "ivcvbco ivbvo",
        { "Aurora,Glass Air,Cathedral Air,Silk Swarm", "Felt Harp,Thumb Tines,Crystal Bell", "Deep Current,Cathedral Air", "Glass Air,Ghost Ooh" } },
    // Rock
    { "Rock", "Arena rock", 128, 0, "MMxm", "rock", 0, 0, 1, plRhythm, "x---x-x-x---x-x- x-x-x-x-x-x-x-x-", "R-R-R-R-R-R-R-R- R---R-R-R---R-R-", 2, "aupd", "ivcvcsbco ivpcvpcsco",
        { "Fuzz Saw,Steel Guitar,Tonewheel Organ", "Steel Guitar,Fuzz Saw", "Finger Bass", "Fuzz Saw,Steel Guitar" } },
    { "Rock", "Punk", 176, 0, "MMMm", "rock", -1, 0, 1, plRhythm, "x-x-x-x-x-x-x-x-", "R-R-R-R-R-R-R-R-", 2, "udp", "ivcvcbco vcvcsco",
        { "Fuzz Saw", "Steel Guitar,Fuzz Saw", "Finger Bass", "Fuzz Saw,Tonewheel Organ" } },
    { "Rock", "Metal", 150, 0, "ppmhh", "metal", -1, 0, 1, plRhythm, "x-xxx-xxx-xxx-xx x---x-xxx---x-xx", "R-RRR-RRR-RRR-RR R---R-RRR---R-RR", 4, "udwt", "ivcvcbsco ivpcvpcsbo",
        { "Fuzz Saw", "Fuzz Saw,Harpsichord", "Finger Bass", "Fuzz Saw,Solo Violin" } },
    { "Rock", "Blues", 96, 0, "xxxm", "blues", 2, 0.6, 1, plRhythm, "x---..x-..x-..x- x-..x-..x-..x-..", "R-3-5-6-8-6-5-3- R---3---5---6---", 3, "pudw", "ivvsvo ivsvso",
        { "Tonewheel Organ,Concert Grand,Steel Guitar", "Steel Guitar,Concert Grand", "Upright Bass,Finger Bass", "Tenor Sax,Steel Guitar" } },
    // Jazz and Latin
    { "Jazz and Latin", "Swing", 132, 0, "MMmh", "jazz", 3, 0.6, 1, plRhythm, "x-....x-..x-.... ...x-.....x-....", "W", 2, "aptu", "ivvbvsso ivbvso",
        { "Concert Grand,Jazz Guitar", "Concert Grand,Vibraphone,Jazz Guitar", "Upright Bass", "Tenor Sax,Trumpet,Clarinet" } },
    { "Jazz and Latin", "Jazz ballad", 64, 0, "MMmh", "jazz", 3, 0.4, 1, plStrum, "x-------x------- x-----------x---", "R-------5------- R-------3---5---", 2, "abpw", "ivvbvo ivbvso",
        { "Concert Grand,Tine Piano,Jazz Guitar", "Concert Grand,Vibraphone", "Upright Bass", "Tenor Sax,Trumpet,Flute" } },
    { "Jazz and Latin", "Bossa nova", 128, 0, "MMMm", "jazz", 3, 0, 1, plRhythm, "x--x--x---x--x-- x-..x-x-..x-x-..", "R-----5-5-----R- R-----5---5---R-", 2, "abp", "ivvbvo ivcvcso",
        { "Nylon Guitar,Tine Piano", "Nylon Guitar,Vibraphone", "Upright Bass", "Flute,Clarinet,Tenor Sax" } },
    { "Jazz and Latin", "Reggaeton", 94, 0, "mmmh", "pop", 0, 0, 1, plRhythm, "x--x--x-x--x--x- x-----x-x-----x-", "R-----R-R--R--R- R--R--R-R--R--5-", 4, "abrw", "icvpcvpco ivpcvpcbo",
        { "Tine Piano,Silk Swarm,Nylon Guitar", "Marimba,Pan Flute,Nylon Guitar", "Deep Current", "Pan Flute,Bright Vowel" } },
    { "Jazz and Latin", "Reggae", 76, 0, "MMmx", "rock", 0, 0.2, 1, plRhythm, "....x.......x... ....x.x.....x.x.", "R---..R-3-..5--- ....R---3---5-..", 2, "abt", "ivcvcbco ivvcvco",
        { "Tonewheel Organ,Jazz Guitar,Concert Grand", "Jazz Guitar,Tonewheel Organ", "Finger Bass", "Trumpet,Brass Section" } },
    // Roots
    { "Roots", "Country", 108, 0, "MMMMx", "rock", 0, 0, 1, plRhythm, "x---x-x-x---x-x- ....x.......x...", "R-------5------- R---....5---3---", 2, "bapu", "ivcvcsco ivvcvcso",
        { "Steel Guitar,Concert Grand,Accordion", "Steel Guitar,Dulcimer", "Upright Bass,Finger Bass", "Solo Violin,Steel Guitar" } },
    { "Roots", "Folk", 96, 1, "MMMd", "rock", 0, 0, 1, plStrum, "x---x-x-x-x- x---x---x---", "R---....5--- R-----------", 2, "bat", "ivvcvco ivcvcbo",
        { "Nylon Guitar,Accordion,Steel Guitar", "Nylon Guitar,Dulcimer,Harp", "Upright Bass", "Pan Flute,Solo Violin,Flute" } },
    { "Roots", "Waltz", 150, 1, "MMhm", "pop", 0, 0, 1, plRhythm, "....x-..x-..", "R---........ R---....5---", 2, "abuw", "ivvbvco ivcvco",
        { "Accordion,Concert Grand,String Orchestra", "Celesta,Harp,Accordion", "Upright Bass,Solo Cello", "Solo Violin,Clarinet" } },
    // Film and game
    { "Film and game", "Epic", 90, 0, "mmmd", "epic", 0, 0, 1, plHeld, "x-------x-x-x-x- x--x--x-x--x--x-", "R---------------", 4, "acwu", "ivpcbccco ivpcvpcco",
        { "String Orchestra,Brass Section,Choir Aah", "Pizzicato Strings,Tremolo Strings,Harp", "Solo Cello,Rust Drone,Upright Bass", "French Horns,Trumpet,Choir Aah" } },
    { "Film and game", "Dark and tense", 80, 0, "hhpp", "dark", 0, 0, 2, plHeld, "x--------------- x-x-x-x-x-x-x-x-", "R--------------- R-------....R---", 2, "wdpt", "ivcvbco ivpcbco",
        { "Tremolo Strings,Rust Drone,Night Choir", "Music Box,Celesta,Frozen Wire", "Rust Drone,Solo Cello", "Solo Violin,Solo Voice" } },
    { "Film and game", "Emotional piano", 68, 0, "MmmM", "epic", 1, 0, 1, plHeld, "x---------------", "R-------5------- R---------------", 2, "abcw", "ivcvcbco ivvcbco",
        { "Concert Grand,Felt Harp", "Concert Grand,Felt Harp,Harp", "Solo Cello,Upright Bass", "Solo Cello,Solo Violin,Choir Ooh" } },
    { "Film and game", "Fantasy", 88, 2, "ddlM", "float", 0, 0, 1, plHeld, "x-----x----- x-----------", "R-----5----- R-----------", 2, "aucwb", "ivcvcbco ivvcbco",
        { "String Orchestra,Harp,Choir Ooh", "Harp,Celesta,Dulcimer", "Solo Cello,Upright Bass", "Pan Flute,Flute,Solo Violin" } },
    { "Film and game", "Retro game", 150, 0, "MMmx", "pop", 0, 0, 1, plRhythm, "x.x.x.x.x.x.x.x. x..x..x.x..x..x.", "R.8.R.8.R.8.R.8. R.R.5.5.8.8.5.5.", 4, "aacwu", "ivvcvbco ivcbvco",
        { "Pulse Width,Basic Shapes", "Pulse Width,Basic Shapes,Music Box", "Basic Shapes,Pulse Width", "Pulse Width,Basic Shapes" } },
};

const std::vector<InstrumentSet> instrumentSets
{
    { "Piano and keys", { "Concert Grand,Tine Piano", "Celesta,Harpsichord,Music Box", "Upright Bass,Finger Bass", "Vibraphone,Tonewheel Organ" } },
    { "Guitars", { "Steel Guitar,Nylon Guitar", "Nylon Guitar,Jazz Guitar,Steel Guitar", "Finger Bass", "Jazz Guitar,Steel Guitar" } },
    { "Orchestra", { "String Orchestra,Brass Section", "Pizzicato Strings,Harp", "Solo Cello", "Flute,Clarinet,Solo Violin,French Horns" } },
    { "Choir and voices", { "Choir Aah,Night Choir", "Choir Ooh,Bright Vowel", "Ghost Ooh,Deep Current", "Solo Voice" } },
    { "Brass and winds", { "Brass Section,French Horns", "Clarinet,Pan Flute", "French Horns,Tenor Sax", "Trumpet,Tenor Sax,Flute" } },
    { "Bells and mallets", { "Vibraphone,Tubular Bells", "Marimba,Kalimba,Glass Drops,Crystal Bell", "Marimba,Deep Current", "Celesta,Music Box,Crystal Bell" } },
    { "Synths", { "Saw Stack,Silk Swarm", "Steel Petals,Pulse Width", "Deep Current,Basic Shapes", "Saw Stack,Bright Vowel" } },
    { "Dreamy pads", { "Aurora,Glass Air,Silk Swarm", "Felt Harp,Thumb Tines", "Cathedral Air,Deep Current", "Ghost Ooh,Halo Fifths" } },
    { "Around the world", { "Accordion,Dulcimer", "Sitar,Dulcimer,Kalimba", "Upright Bass", "Shakuhachi,Pan Flute,Sitar" } },
};
int findType (const juce::String& n) { for (size_t i = 0; i < songTypes.size(); ++i) if (n == songTypes[i].name) return (int) i; return -1; }
}
