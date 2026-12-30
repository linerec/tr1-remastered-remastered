#pragma once
#include "machine_paint.h"

namespace trmod { namespace lasttrain {
inline constexpr const wchar_t* names[] = {
    L"Mabel Adney", L"Iris Ball", L"Edwin Barle", L"Lenna Beale", L"Roy Beech", L"Owen Bell", L"Joe Birk",
    L"Guy Blent", L"Jean Brook", L"May Carr", L"Norman Clay", L"Stan Cuff", L"Rose Dene", L"Ada Dort",
    L"Ernest Dunn", L"Lew Ebb", L"Roy Fen", L"Jules Firth", L"Bet Flack", L"John Frame", L"Nell Frost",
    L"Doris Gale", L"Geoff Garth", L"Olive Gray", L"Ena Gull", L"Albert Haigh", L"Samuel Hill", L"Tom Hobb",
    L"Norma Holt", L"Ida Keen", L"Martha Lake", L"Sid Lang", L"Edith Leat", L"Kit Lowe", L"Bert Mallow",
    L"Ida Marsh", L"Luke May", L"Elsie Moss", L"Lenna Moss", L"Kit Noll", L"Fred Oast",
    L"Dora Penn", L"Vera Pike", L"Edwin Pott", L"Ivy Quick", L"Elsie Reed", L"Frank Rye", L"Mabel Rusk",
    L"Bob Salt", L"Connie Shaw", L"Reg Slade", L"Violet Snow", L"Ben Stile", L"Elsie Teal", L"Fred Tern",
    L"Anne Toll", L"Sid Turn", L"Joe Upton", L"Nora Venn", L"Alf Vale", L"Lou Wren"
};
static_assert(sizeof names / sizeof *names == 61,"the passengers");
inline void plate(paint::Canvas& c) {
    constexpr uint32_t gold=0xffebc884, edge=0xffa78552;
    c.box(0,0,960,800,0xff392c21);
    c.frame(5,5,950,790,edge,6);
    c.frame(16,16,928,768,gold,1);
    for (float x : {31.f,929.f}) for (float y : {31.f,769.f}) {
        c.disc(x,y,6,6,edge);
        c.line(x-3,y-2,x+3,y+2,0xff29241a,2);
    }
    c.text(L"B E A C O N   H A L T",L"Georgia",39,gold,0,19,960,c.CENTRE);
    c.text(L"19 JANUARY 1962     /     23.47",L"Georgia",21,gold,0,75,960,c.CENTRE);
    c.line(50,119,910,119,edge,2);
    for (int i=1;i<3;++i) c.line(i*296.f+36,140,i*296.f+36,747,edge,1);
    for (int i=0;i<61;++i) {
        const int column=i<21 ? 0 : i<41 ? 1 : 2;
        c.text(names[i],L"Georgia",22,gold,36.f+column*296.f,135.f+(i-column*20-(column?1:0))*29,296,c.CENTRE);
    }
    c.speckle(2347,.018f);
}
inline void volume(paint::Canvas& c) {
    constexpr uint32_t ink=0xff332922;
    c.box(0,0,960,680,0xff542c20);
    for (int side=0;side<2;++side) {
        const float x=side ? 488.f : 16.f;
        for (int i=0;i<5;++i)
            c.box(x+i,12.f+3*i,456,654.f-5*i,i%2 ? 0xffbb9461 : 0xffe8d6ae);
        c.text(L"Kingsmere Courier",L"Georgia",41,ink,x,42,456,c.CENTRE,true);
        c.line(x+22,101,x+433,101,ink,3);
        c.text(side ? L"21 JANUARY 1962" : L"19 JANUARY 1962",L"Georgia",21,ink,x,106,456,c.CENTRE,true);
        c.line(x+22,139,x+433,139,ink,1);
        c.text(side ? L"THE MONDAY SALE" : L"RIVER STILL RISING",L"Georgia",33,ink,x,152,456,c.CENTRE,true);
        static const wchar_t* copy[]={
            L"The river was still rising at noon today. The lower steps have gone under and the swans are on the green. Two boats came up as far as the market. One of them brought the post.",
            L"There was a queue for sand at the yard this morning. The foreman said he had plenty of sand. What he wanted was sacks. The brewery has sent a lorry round to the mill.",
            L"At High Street the men on the late turn have put their bicycles up in the parcels office. The booking clerk said the trains were keeping good time in spite of the weather.",
            L"Dealings in railway shares will begin at ten tomorrow morning. A list of the lots is on view in the hall. The public will be admitted by the side entrance in Station Square.",
            L"The company secretary left for town on the early train yesterday. His office says the sale will go ahead. Copies of the revised plan are to be had from the head office.",
            L"The first name on the list belongs to a lady who used to sell tickets at High Street. She has saved a shilling a week since the war and means to buy a share for each of her sons."
        };
        for (int j=0;j<3;++j) {
            const float a=x+32+136*j;
            c.text(copy[3*side+j],L"Georgia",15,ink,a,214,128,c.LEFT,false,false,true);
            if (j) c.line(a-5,218,a-5,405,0xff886d50,1);
        }
        const float b=x+30;
        c.frame(b,427,403,206,ink,3);
        c.frame(b+5,432,393,196,ink,1);
        c.text(side ? L"SALE OF SHARES" : L"THE LANTERN LINE",L"Georgia",29,ink,b,442,403,c.CENTRE,true);
        c.line(b+27,486,b+376,486,ink,1);
        if (side) {
            c.text(L"STATION SQUARE",L"Georgia",21,ink,b,498,403,c.CENTRE,true);
            c.text(L"Monday, 22nd January",L"Georgia",28,ink,b,531,403,c.CENTRE,false,true);
            c.text(L"DOORS OPEN AT HALF PAST NINE",L"Georgia",16,ink,b,584,403,c.CENTRE,true);
        } else {
            c.text(L"Late service from Station Square",L"Georgia",21,ink,b,497,403,c.CENTRE,false,true);
            c.line(b+27,548,b+376,548,ink,4);
            for (int i=0;i<3;++i) {
                const float u=b+70+130*i;
                c.disc(u,548,10,10,ink);
                c.disc(u,548,6,6,0xffe8d6ae);
                c.text(i==0 ? L"Station Sq." : i==1 ? L"Beacon Halt" : L"High St.",L"Georgia",17,ink,u-62,569,124,c.CENTRE,true);
            }
        }
    }
    for (int j=0;j<32;++j) c.box(448.f+j,18,64.f-2*j,644,0x0a321503);
    c.shape({479,15,520,24,511,597,514,658,479,659},0x8d352016);
    c.shape({479,15,512,24,506,599,509,651,479,660},0xfff9eac1);
    c.line(481,22,481,656,0xff815e3e,4);
    c.speckle(1962,.053f);
}
inline void route(paint::Canvas& c) {
    constexpr uint32_t ink=0xff184236;
    c.box(0,0,960,340,0xfff0e6cb);
    c.frame(8,8,944,324,ink,4);
    c.text(L"THE LANTERN LINE",L"Georgia",38,ink,0,30,960,c.CENTRE,true);
    c.line(0,162,960,162,0xffaf3923,21);
    for (int i=0;i<3;++i) {
        const float x=160+i*320.f;
        c.disc(x,162,26,26,ink);
        c.disc(x,162,17,17,0xfff0e6cb);
        c.text(i==0?L"Station Square":i==1?L"Beacon Halt":L"High Street",L"Georgia",32,ink,x-155,213,310,c.CENTRE,true);
    }
    c.speckle(847,.024f);
}
} }
