// The August bank holiday display. Time at the mortar, metres above water,
// northing in blocks. All clocks including the sound desk use this score.
#pragma once
namespace trmod::moments {
enum Flower { Peony, Mum, Willow, Crackle, Pearl };
struct Shell { float time, height, north; Flower flower; int dye; };
inline constexpr float barge=445, rise=1.86f;
inline constexpr float pigment[][3]={
    {1,.067f,.115f},{.065f,.57f,1},{1,.57f,.126f},{.062f,1,.47f},{1,.085f,.53f},{.55f,.33f,1}
};
inline constexpr Shell display[]={
    {0,134,103,Mum,0},{.31f,126,47,Pearl,1},{1.44f,183,71,Willow,2},
    {3.62f,132,112,Peony,3},{4.23f,144,34,Crackle,4},
    {5.67f,142,70,Pearl,0},{5.91f,165,122,Willow,2},{6.33f,121,29,Mum,3},
    {8.61f,200,84,Mum,5},{9.74f,129,51,Peony,4},
    {11,134,108,Peony,0},{11.47f,125,32,Mum,1},{12,188,72,Crackle,2},
    {14.6f,127,76,Willow,2},{15.1f,159,38,Willow,2},{15.41f,171,111,Willow,2},
    {19,140,94,Pearl,1},{19.82f,151,57,Mum,3},{20.6f,197,79,Peony,4},
    {23,121,26,Crackle,0},{23.43f,134,61,Crackle,2},{23.86f,147,93,Crackle,3},{24.29f,160,124,Crackle,1},
    {26.65f,140,54,Mum,5},{27.13f,133,97,Pearl,4},{28.4f,188,70,Willow,2},
    {30.2f,129,112,Mum,0},{30.56f,123,36,Mum,1},{32,174,85,Crackle,3},
    {34.1f,132,65,Peony,4},{34.6f,188,38,Willow,2},{34.8f,165,118,Willow,2},
    {37,122,93,Pearl,5},{37.76f,147,47,Pearl,0},{38.15f,194,70,Peony,3},
    {40.4f,122,41,Mum,1},{41.12f,135,107,Mum,1},{42.26f,177,78,Crackle,2},
    {44.92f,124,121,Peony,3},{45.36f,141,79,Peony,0},{45.8f,149,31,Peony,5},
    {47,191,65,Mum,2},{49.47f,130,105,Crackle,1},{49.7f,133,43,Crackle,4},
    {51,160,72,Pearl,2},{52.7f,137,35,Mum,0},{53,132,110,Mum,0},
    {54,120,74,Willow,2},
    // Silence. Twelve seconds of overlapping fans, then the gold rain.
    {62,120,40,Mum,0},{62.47f,150,84,Crackle,3},{63,126,121,Peony,1},
    {63.6f,175,56,Willow,2},{64.35f,123,95,Pearl,4},{65,138,28,Crackle,0},
    {65.64f,188,115,Mum,5},{66.21f,142,60,Mum,1},{66.93f,126,34,Peony,3},
    {67.5f,135,94,Pearl,0},{68.18f,185,71,Willow,2},{68.89f,140,113,Crackle,3},
    {69.53f,129,33,Mum,4},{70.06f,127,78,Pearl,1},{70.72f,166,101,Mum,0},
    {71.3f,130,30,Willow,2},{71.83f,120,122,Willow,2},{72.23f,170,71,Willow,2},
    {72.89f,200,98,Crackle,2},{73.31f,169,45,Crackle,2},{73.92f,129,75,Pearl,2}
};
}
