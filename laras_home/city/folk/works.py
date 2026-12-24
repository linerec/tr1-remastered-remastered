"""Who gives work in Kingsmere, since when, to how many, and as what. Years and headcounts are history: the port sheds men
with the boxes, the yard with the last order, the tills and the telephones take on their daughters.

TITLES  key: English | Korean | look at work | hours | pay 1..5 | schooling 0..3 | share of women before 1945, 1970, now | field | years
HOUSES  the employers with a name. at: (kinds, u, v, how many doors); heads: {year: people}
SMALL   small trades that rent what works and offices are left; TRADES the shops, by the sign over the door
"""
TITLES = {}
# Nobody younger does this. What is not here may be begun straight from school.
LEAST = dict(bus_driver=21, tram_driver=21, lorry=21, taxi=22, driver_train=22, driving_i=25, straddle=20, crane=20, launch=20, constable=19, sergeant=26, detective=25, fireman=18, ambulance=20, security=18, barmaid=18, barman=18, conductor=18, stewardess=18, stoker=18, fireman_loco=17,
             estate_neg=18, nurse=18, midwife=22, sister=25, bookmaker=21, undertaker=20, coastguard=18, radio_op=18, milkman=17, postman=17, roofer=16, scaffolder=17, guard_train=20, signalman=19, warden=20, usher=18, caller=18, home_help=20, care=18, childminder=20, manager_shop=23, manager=26, tally=17, customs=20)


def _t(key, en, ko, look, hours, pay, edu, f0, f1, f2, field='', a=0, b=3000):
    TITLES[key] = dict(en=en, ko=ko, look=look, hours=hours, pay=pay, edu=edu, f=(f0, f1, f2), field=field or key, a=a, b=b)


for row in """
docker|docker|부두 노동자|docker|early,late|3|0|0|0|.02|docks|0|1989
stevedore|berth operator|선석 작업원|docker|early,late,night|3|0|0|0|.04|docks|1985|3000
crane|crane driver|크레인 기사|docker|early,late,night|4|0|0|0|.02|docks
straddle|straddle-carrier driver|스트래들 캐리어 기사|docker|early,late,night|4|0|0|0|.03|docks|1974|3000
tally|tally clerk|검수원|man|early,late|3|1|.02|.1|.35|shipping
rigger|rigger|줄걸이 작업원|docker|day7|3|0|0|0|0|docks
lockkeeper|lock keeper|갑문지기|docker|early,late|2|0|0|0|.05|docks
port_office|port clerk|항만 사무원|office|office|3|1|.1|.4|.6|shipping
pilot|ship's pilot|도선사|office|early,late|5|2|0|0|0|pilotage
launch|pilot launch coxswain|도선선 정장|docker|early,late|3|0|0|0|.05|boats
customs|customs officer|세관원|office|early,late|4|2|0|.02|.3|customs
fitter|fitter|조립공|builder|day7|3|1|0|0|.02|engineering
welder|welder|용접공|builder|day7|3|1|.02|.01|.03|welding|1925|3000
plater|plater|철판공|builder|day7|3|1|0|0|0|shipbuilding
shipwright|shipwright|배 목수|builder|day7|3|1|0|0|.02|shipbuilding
riveter|riveter|리벳공|builder|day7|2|0|0|0|0|shipbuilding|0|1955
marine_elec|marine electrician|선박 전기공|builder|day7|3|1|0|0|.02|electrics|1920|3000
painter_yard|yard painter|조선소 도장공|builder|day7|2|0|0|0|.05|decorating
yard_labour|yard labourer|조선소 잡역부|builder|day7|2|0|.03|0|.03|shipbuilding
draughtsman|draughtsman|제도사|office|office|4|2|.02|.1|.25|drawing
foreman_yard|yard foreman|조선소 반장|builder|day7|4|1|0|0|0|shipbuilding
yard_office|wages clerk at the yard|조선소 경리|office|office|3|1|.2|.5|.8|bookkeeping
skipper|trawler skipper|트롤선 선장|docker|fishing|4|0|0|0|0|fishing
deckhand|deckhand|어선 갑판원|docker|fishing|2|0|0|0|.01|fishing
netmaker|net maker|그물 수선공|woman|day8|2|0|.7|.7|.6|nets
filleter|fish filleter|생선 손질 작업자|woman|dawn|2|0|.7|.75|.7|fish
lumper|fish lumper|어시장 하역인|docker|dawn|2|0|0|0|.02|fish
auctioneer|fish auctioneer|어시장 경매인|man|dawn|4|1|0|0|.05|fish
merchant_fish|fish merchant|수산물 도매상|man|dawn|4|0|.02|.05|.1|fish
packer|packer|포장 작업자|woman|early,late|2|0|.7|.7|.65|packing
brewer|brewer|양조 기술자|man|day7|4|2|0|0|.15|brewing
cooper|cooper|통장이|builder|day7|3|1|0|0|0|cooperage
cellarman|cellarman at the brewery|양조장 저장고 담당|docker|day7|2|0|0|0|.05|brewing
drayman|drayman|맥주 배달원|docker|day7|2|0|0|0|.02|haulage
bottling|bottling hand|병입 라인 작업자|woman|early,late|2|0|.6|.6|.5|packing
stoker|stoker|화부|docker|early,late,night|2|0|0|0|0|power|0|1975
power_op|control room operator|발전소 제어실 근무자|man|early,late,night|4|2|0|0|.05|power|1933|3000
power_fitter|power station fitter|발전소 정비공|builder|early,late,night|3|1|0|0|.03|power|1933|3000
coal|coal hand|석탄 하역원|docker|early,late|2|0|0|0|0|power
gas_fitter|gas fitter|가스 설비공|builder|day8|3|1|0|0|.03|gas
driver_train|train driver|기관사|man|early,late,night|4|0|0|0|.03|railways
fireman_loco|locomotive fireman|기관차 화부|docker|early,late|2|0|0|0|0|railways|0|1967
guard_train|train guard|열차 차장|police|early,late|3|0|0|.02|.2|railways
signalman|signalman|신호수|man|early,late,night|3|1|.03|.02|.08|railways
porter|station porter|역 짐꾼|man|early,late|2|0|.05|.02|.1|railways|0|1993
ticket_rail|ticket clerk|매표원|office|early,late|2|1|.1|.2|.5|railways
platelayer|track worker|선로 보수원|builder|day7,night|2|0|0|0|.02|railways
buffet|station buffet assistant|역 식당 점원|woman|early,late|1|0|.8|.85|.75|catering
tram_driver|tram driver|전차 운전사|man|early,late|3|0|0|0|0|buses|0|1952
bus_driver|bus driver|버스 기사|man|early,late|3|0|0|.02|.12|buses|1920|3000
conductor|bus conductor|버스 차장|man|early,late|2|0|.2|.45|.4|buses|1920|1984
bus_mechanic|bus mechanic|버스 정비사|builder|early,late|3|1|0|0|.02|engines|1920|3000
bus_office|traffic clerk at the depot|차고 배차 직원|office|office|2|1|.1|.4|.6|buses
council_clerk|council officer|시청 공무원|office|office|3|2|.1|.35|.55|council
typist|typist|타자수|office|office|2|1|.8|.95|.95|typing|1905|1992
planner|planning officer|도시계획 담당자|office|office|4|3|0|.05|.35|planning|1948|3000
councillor|councillor|시의원|office|office|3|1|.02|.12|.3|council
dustman|dustman|환경미화원|docker|dawn_day|2|0|0|0|.01|refuse
roadman|road mender|도로 보수원|builder|day7|2|0|0|0|.01|roads
park_keeper|park keeper|공원 관리인|warden|day8|2|0|0|.02|.12|gardening
gardener|council gardener|시 소속 정원사|man|day7|2|0|0|.03|.2|gardening
warden|traffic warden|주차 단속원|warden|day9|2|0|0|.3|.55|parking|1962|3000
rent|rent officer|임대료 담당 공무원|office|office|3|1|.05|.2|.5|housing
baths|pool attendant|수영장 안전요원|man|early,late|2|0|.3|.4|.5|swimming
librarian|librarian|사서|office|library|3|2|.5|.75|.8|books
social|social worker|사회복지사|woman|office|3|3|0|.6|.7|social_work|1960|3000
nurse|nurse|간호사|woman|early,late,night|3|2|1|.97|.88|nursing
sister|ward sister|수간호사|woman|early,late|4|2|1|1|.92|nursing
midwife|midwife|조산사|woman|early,late|3|2|1|1|.98|nursing
doctor|hospital doctor|병원 의사|office|early,late|5|3|.03|.1|.35|medicine
hosp_porter|hospital porter|병원 이송 담당|man|early,late,night|2|0|0|.03|.1|hospital
hosp_domestic|ward domestic|병동 미화원|woman|dawn_day|1|0|.95|.95|.85|cleaning
hosp_office|medical records clerk|의무기록 담당|office|office|2|1|.5|.85|.9|records
lab|laboratory technician|검사실 기사|office|office|3|2|.1|.4|.55|laboratory|1930|3000
ambulance|ambulanceman|구급대원|man|early,late,night|3|1|0|.02|.25|first_aid|1920|3000
postman|postman|집배원|man|dawn|2|0|.02|.03|.1|post
sorter|mail sorter|우편 분류원|man|night,early|2|0|.05|.15|.3|post
post_clerk|post office clerk|우체국 창구 직원|office|day9|2|1|.4|.55|.65|post
operator|telephone operator|전화 교환원|office|early,late,night|2|1|.95|.92|.7|telephones|1910|3000
phone_eng|telephone engineer|전화 기술자|builder|day8|3|1|0|0|.04|telephones|1912|3000
constable|police constable|순경|police|early,late,night|3|1|0|.05|.17|policing
sergeant|police sergeant|경사|police|early,late|4|1|0|.03|.12|policing
detective|detective constable|형사|office|office|4|1|0|.06|.18|policing|1920|3000
fireman|fireman|소방관|man|early,night|3|1|0|0|.02|firefighting
bank_clerk|bank clerk|은행원|office|office|3|1|.05|.5|.7|banking
bank_manager|bank manager|은행 지점장|office|office|5|2|0|.01|.2|banking
insurance_clerk|insurance clerk|보험사 직원|office|office|3|1|.1|.5|.6|insurance
insurance_agent|insurance agent|보험 외판원|office|day9|3|1|0|.03|.15|insurance
solicitor|solicitor|사무변호사|office|office|5|3|0|.04|.35|law
legal_sec|legal secretary|법률 사무원|office|office|3|1|.5|.95|.95|law
accountant|accountant|회계사|office|office|4|3|0|.05|.3|bookkeeping
bookkeeper|bookkeeper|경리|office|office|3|1|.3|.6|.75|bookkeeping
secretary|secretary|비서|office|office|3|1|.6|.97|.96|typing
architect|architect|건축가|office|office|5|3|0|.03|.18|building
surveyor|surveyor|측량사|office|office|4|2|0|.01|.1|building
estate_neg|estate agent's negotiator|부동산 중개인|office|day9|3|1|0|.1|.45|property
shipping_clerk|shipping clerk|해운사 직원|office|office|3|1|.1|.35|.5|shipping
reporter|newspaper reporter|신문 기자|office|day9|3|2|.05|.15|.4|newspapers
printer_c|compositor|식자공|builder|early,late|3|1|0|0|.05|printing|0|1988
printer|printer|인쇄공|builder|early,late|3|1|0|.02|.1|printing
presenter|radio presenter|라디오 진행자|man|radio|3|2|0|0|.35|radio|1975|3000
producer_r|radio producer|라디오 프로듀서|man|day9|3|3|0|0|.45|radio|1975|3000
caller|telephone sales agent|전화 상담원|office|early,late|2|1|0|0|.66|telephone_sales|1986|3000
team_lead|team leader on the telephones|전화 상담팀 팀장|office|office|3|1|0|0|.55|telephone_sales|1986|3000
programmer|computer programmer|컴퓨터 프로그래머|office|office|4|3|0|.15|.22|computers|1968|3000
engineer_e|electronics engineer|전자 기술자|office|office|4|3|0|.02|.1|electronics|1950|3000
manager|manager|관리자|office|office|4|2|0|.04|.28|management
teacher|teacher|교사|office|school|4|3|.6|.55|.62|teaching
classroom|classroom assistant|보조 교사|woman|school|1|0|.9|.9|.9|teaching|1970|3000
head|head teacher|교장|office|school|5|3|.3|.3|.45|teaching
infant|infant teacher|저학년 교사|woman|school|3|2|.98|.98|.95|teaching
caretaker_s|caretaker|건물 관리인|man|school_care|2|0|0|.01|.05|maintenance
dinner|dinner lady|급식 조리원|woman|dinner|1|0|1|1|.98|catering|1920|3000
lecturer|college lecturer|전문학교 강사|office|school|4|3|.05|.15|.4|teaching
assembler|assembler|조립 라인 작업자|woman|early,late|2|0|.5|.7|.65|electronics|1920|3000
machinist|sewing machinist|재봉사|woman|day8|2|0|.97|.97|.93|sewing
knitter|hosiery knitter|편직공|woman|early,late|2|0|.8|.8|.8|knitting
biscuit|biscuit factory hand|과자 공장 작업자|woman|early,late|2|0|.75|.75|.65|biscuits|1924|3000
oven|ovenman|과자 공장 오븐 기사|man|early,late,night|3|0|0|.01|.08|biscuits|1924|3000
tobacco|cigarette packer|담배 포장공|woman|day8|2|0|.8|.8|.8|packing|0|1984
tanner|tannery hand|무두질공|docker|day7|2|0|.05|.05|0|tanning|0|1960
ropemaker|rope maker|밧줄 제조공|docker|day7|2|0|.3|.3|0|ropes|0|1962
laundress|laundry hand|세탁 작업자|woman|day7|1|0|.93|.92|.9|laundry
machinist_e|machine-tool operator|공작기계 기사|builder|day7|3|1|.05|.03|.05|engineering
toolmaker|toolmaker|공구 제작공|builder|day7|4|1|0|0|.01|engineering
storekeeper|storeman|창고 담당|builder|day8|2|0|0|.03|.1|stores
lorry|lorry driver|화물차 기사|builder|lorry|3|0|0|0|.02|haulage|1915|3000
carter|carter|짐마차꾼|docker|day7|2|0|0|0|0|haulage|0|1948
bricklayer|bricklayer|벽돌공|builder|day7|3|1|0|0|.01|building
carpenter|carpenter|목수|builder|day7|3|1|0|0|.02|joinery
plumber|plumber|배관공|builder|day8|3|1|0|0|.01|plumbing
electrician|electrician|전기공|builder|day8|3|1|0|0|.02|electrics|1908|3000
decorator|painter and decorator|도장공|builder|day8|2|0|0|0|.05|decorating
roofer|roofer|지붕 수리공|builder|day7|3|0|0|0|0|roofing
scaffolder|scaffolder|비계공|builder|day7|3|0|0|0|0|building
labourer|building labourer|건설 현장 인부|builder|day7|2|0|0|0|.01|building
window|window cleaner|유리창 청소부|builder|day8|2|0|0|.01|.03|windows
sweep|chimney sweep|굴뚝 청소부|builder|day8|2|0|0|0|.03|chimneys
mechanic|motor mechanic|자동차 정비사|builder|day8|3|1|0|0|.02|engines|1912|3000
taxi|taxi driver|택시 기사|man|taxi|2|0|0|.01|.06|taxis
controller|taxi controller|택시 배차원|woman|taxi|2|0|0|.4|.5|taxis|1950|3000
servant|housemaid|하녀|woman|servant|1|0|.97|.9|.9|housework|0|1950
cook_house|cook in a private house|가정집 요리사|woman|servant|2|0|.98|.9|.9|cooking|0|1955
charwoman|cleaner|청소원|woman|cleaner|1|0|.99|.98|.88|cleaning
home_help|home help|가정 방문 도우미|woman|pt_am|1|0|1|1|.95|care|1948|3000
childminder|childminder|아이 돌보미|woman|home_day|1|0|1|1|.98|children|1950|3000
care|care assistant|요양보호사|woman|early,late,night|1|0|0|.95|.88|care|1965|3000
warden_h|warden|시설 원장|woman|day9|3|1|0|.8|.7|care|1965|3000
hotel_recep|hotel receptionist|호텔 접수원|office|early,late|2|1|.5|.8|.75|hotels
chambermaid|chambermaid|객실 청소원|woman|pt_am|1|0|1|1|.95|hotels
hotel_porter|hall porter|호텔 짐꾼|man|early,late,night|2|0|0|0|.04|hotels
waiter|waiter|음식점 종업원|man|evening_split|1|0|.4|.5|.5|catering
chef|cook|요리사|man|evening_split|3|1|.05|.05|.15|cooking
kitchen|kitchen porter|주방 보조|man|evening_split|1|0|.3|.3|.3|catering
barmaid|barmaid|술집 종업원|woman|pub_eve|1|0|1|1|1|pubs
barman|barman|바텐더|man|pub_eve|1|0|0|0|0|pubs
landlord|publican|술집 주인|man|pub|4|0|.2|.15|.3|pubs
shopkeeper|shopkeeper|가게 주인|man|shop|3|0|.25|.25|.38|shop
assistant|shop assistant|가게 점원|woman|shop|1|0|.5|.75|.7|shop
manager_shop|shop manager|지점 관리자|man|shop|3|1|.1|.2|.5|shop
saturday|Saturday job in a shop|토요일 가게 아르바이트|youngwoman|saturday|1|0|.7|.8|.6|shop|1950|3000
stall|market trader|시장 상인|man|market|3|0|.3|.3|.36|market
stall_help|help on a market stall|시장 좌판 일꾼|man|market|1|0|.4|.4|.45|market
usher|usher|극장 안내원|woman|evening|1|0|.9|.9|.65|cinema|1910|3000
projection|projectionist|영사 기사|man|evening|2|1|0|0|.05|cinema|1910|3000
stagehand|stage hand|무대 담당|builder|evening|2|0|0|0|.2|theatre
wardrobe|wardrobe keeper|의상 담당|woman|day9|2|0|1|1|.95|theatre
box_office|box office clerk|매표소 직원|woman|day9|2|1|.4|.8|.75|theatre
pier_hand|pier attendant|부두 놀이터 직원|man|day9|1|0|.1|.2|.3|funfair
ride|ride operator|놀이기구 운전원|man|day9|2|0|0|.02|.08|funfair
arcade|change attendant at the arcade|오락실 환전원|woman|early,late|1|0|0|.6|.6|funfair|1958|3000
groundsman|groundsman|경기장 관리인|man|day8|2|0|0|0|.03|turf
footballer|footballer|축구 선수|youngman|training|4|0|0|0|0|football|1912|3000
trainer|trainer with City Rovers|시티 로버스 코치|man|training|3|0|0|0|.03|football|1912|3000
curator|curator|학예사|office|museum|3|3|.05|.2|.5|museums
museum_att|attendant|박물관 안내원|warden|museum|2|0|0|.1|.4|museums
clergy|clergyman|성직자|man|church|3|3|0|0|.1|church
verger|verger|성당지기|man|church|2|0|0|.02|.15|church
organist|organist|오르간 연주자|man|church|3|3|.03|.05|.15|music
imam|imam|이맘|man|church|2|2|0|0|0|church|1970|3000
granthi|granthi|그란티|man|church|2|1|0|0|0|church|1965|3000
radio_op|coast station radio officer|해안국 통신사|man|early,late,night|3|2|0|0|.08|morse|1908|3000
coastguard|coastguard|해안경비대원|man|early,late,night|3|1|0|0|.08|sea_rescue
lifeboat|lifeboat mechanic|구명정 정비사|docker|day8|3|1|0|0|0|engines|1908|3000
seaman|merchant seaman|상선 선원|docker|sea|3|0|0|0|.02|the_sea
stewardess|ferry steward|여객선 승무원|woman|ferry|2|0|0|.5|.75|ferries|1930|3000
ferry_hand|ferry deckhand|여객선 갑판원|docker|ferry|3|0|0|0|.03|ferries
ferry_office|booking clerk|예약 담당 직원|office|early,late|2|1|.2|.6|.7|ferries
security|security guard|경비원|police|night,late|2|0|0|.01|.08|security|1960|3000
water_eng|waterworks engineer|정수장 기사|builder|early,late|3|1|0|0|.06|water
scrap|scrap dealer|고물상|builder|day8|3|0|0|.02|.04|scrap
driving_i|driving instructor|운전 강사|man|day9|3|0|0|.05|.2|driving|1925|3000
dentist|dentist|치과의사|office|office|5|3|.03|.08|.3|dentistry
gp|family doctor|동네 의사|office|office|5|3|.03|.1|.38|medicine
dental_n|dental nurse|치과 간호사|woman|office|2|1|1|1|1|dentistry|1930|3000
recep_dr|surgery receptionist|병원 접수원|woman|office|2|1|1|1|.99|medicine
vet|vet|수의사|office|office|5|3|0|.05|.5|animals
photographer|photographer|사진사|man|shop|3|1|.1|.1|.25|photography
hairdresser|hairdresser|미용사|youngwoman|shop|2|0|.3|.8|.88|hair
butcher_a|butcher|정육사|man|shop|2|0|0|.02|.05|butchery
baker_b|baker|제빵사|man|baker|2|0|.03|.03|.12|baking
artist|artist|화가|man|day9|2|2|.2|.25|.45|painting
potter|potter|도예가|woman|day9|2|1|.2|.4|.55|pottery
sailmaker|sailmaker|돛 제작자|builder|day8|3|1|.05|.02|.15|sails
boatbuilder|boatbuilder|목선 장인|builder|day8|3|1|0|0|.04|boats
undertaker|funeral director|장의사|office|day9|4|1|0|.02|.12|funerals
musician|musician|음악가|man|evening|2|1|.15|.15|.3|music
bookmaker|betting shop clerk|마권 판매소 직원|man|day9|2|1|0|.3|.55|betting|1961|3000
milkman|milkman|우유 배달원|man|dawn|2|0|.02|.01|.06|milk
interpreter|interpreter|통역사|office|office|3|3|.3|.5|.6|languages
exec_kr|export manager|수출 담당 과장|office|office|5|3|0|0|.1|electronics|1991|3000
detective_p|private inquiry agent|사립 조사원|man|day9|3|0|0|.03|.1|inquiries
""".strip().split('\n'):
    r = row.split('|')
    _t(r[0], r[1], r[2], r[3], r[4].split(','), int(r[5]), int(r[6]), float(r[7]), float(r[8]), float(r[9]), r[10] if len(r) > 10 else '',
       int(r[11]) if len(r) > 11 else 0, int(r[12]) if len(r) > 12 else 3000)

HOUSES = {}


def _h(key, en, ko, at, heads, titles, **k):
    HOUSES[key] = dict(en=en, ko=ko, at=at, heads={int(a): int(b) for a, b in (q.split(':') for q in heads.split())},
                       titles=[(a, float(b)) for a, b in (q.split(':') for q in titles.split())], **k)


W, O, H = ('works',), ('office',), ('hall',)
WO = ('works', 'office')
_h('port', 'the port', '항만', (W, 452, 388, 8), '1905:620 1912:560 1920:640 1932:430 1941:380 1955:660 1967:600 1974:400 1984:270 1989:210 1992:140 1997:118',
   'docker:60 stevedore:26 crane:8 straddle:14 tally:9 rigger:6 lockkeeper:3 port_office:12', full='Port of Kingsmere', fullko='킹스미어 항만공사')
_h('pilots', 'the pilots', '도선사 사무소', (O, 348, 298, 1), '1905:14 1950:18 1980:16 1997:15', 'pilot:7 launch:6 port_office:2', full='Kingsmere Pilots', fullko='킹스미어 도선사회')
_h('customs', 'the Custom House', '세관', (O, 334, 300, 1), '1905:30 1950:42 1980:44 1992:26 1997:24', 'customs:12 typist:2 secretary:1')
_h('straker', "Straker's Yard", '스트레이커 조선소', (W, 470, 488, 6),
   '1905:410 1914:520 1918:720 1922:380 1931:150 1934:90 1938:420 1943:860 1948:620 1958:640 1966:560 1974:430 1981:360 1984:260 1990:210 1997:148',
   'fitter:24 welder:16 plater:14 shipwright:10 riveter:12 marine_elec:9 painter_yard:7 yard_labour:14 draughtsman:5 foreman_yard:4 yard_office:4',
   full='Straker & Sons, ship repairers', fullko='스트레이커 앤드 선스 선박 수리')
_h('fish', 'the fish quay', '어항', (W, 336, 140, 4), '1905:230 1920:250 1938:260 1950:250 1965:220 1975:170 1983:130 1991:92 1997:64',
   'skipper:12 deckhand:30 netmaker:6 lumper:10 auctioneer:1 merchant_fish:4')
_h('polar', 'Polar Quay cold store', '폴라 키 냉동 창고', (W, 322, 158, 3), '1948:40 1965:110 1978:130 1990:92 1997:74', 'filleter:30 packer:16 lorry:5 storekeeper:4 bookkeeper:2 manager:2')
_h('tarn', "Tarn's brewery", '탄 양조장', (W, 129, 174, 1), '1905:120 1930:130 1955:150 1975:120 1990:74 1997:58',
   'brewer:4 cooper:4 cellarman:10 drayman:8 bottling:12 bookkeeper:3 fitter:2', full='Tarn & Sons, Fine Ales', fullko='탄 앤드 선스 양조장')
_h('electric', 'Weir Lane Power Station', '위어 레인 발전소', (W, 11, 284, 1), '1933:120 1950:190 1965:220 1980:170 1990:110 1997:76',
   'stoker:12 power_op:12 power_fitter:16 coal:9 electrician:5 secretary:2 security:2')
_h('gas', 'the gasworks', '가스 공장', (W, 322, 345, 2), '1905:170 1930:190 1955:180 1970:70 1974:22 1997:16', 'stoker:10 gas_fitter:14 coal:8 bookkeeper:2')
_h('rail', 'the railway', '철도', (('station',), 252, 420, 3), '1905:290 1925:320 1948:300 1962:260 1970:180 1985:130 1993:98 1997:78',
   'driver_train:18 fireman_loco:12 guard_train:10 signalman:7 porter:12 ticket_rail:8 platelayer:14 buffet:4', full='South Mere Railway', fullko='사우스 미어 철도')
_h('buses', 'the bus depot', '버스 차고', (W, 188, 421, 1), '1905:110 1930:190 1952:240 1970:200 1986:130 1997:92',
   'tram_driver:30 bus_driver:44 conductor:36 bus_mechanic:9 bus_office:4', full='Merebus', fullko='미어버스')
_h('council', 'the council', '시청', (H, 275, 272, 2), '1905:130 1930:210 1950:300 1975:380 1988:300 1997:236',
   'council_clerk:34 typist:9 secretary:4 planner:4 councillor:7 dustman:18 roadman:10 park_keeper:4 gardener:8 warden:5 rent:5 social:9 home_help:12 programmer:1',
   full='Kingsmere City Council', fullko='킹스미어 시청')
_h('infirmary', 'the Infirmary', '시립 병원', (O, 283, 312, 3), '1905:60 1930:110 1948:170 1970:260 1990:270 1997:238',
   'nurse:42 sister:6 midwife:6 doctor:10 hosp_porter:9 hosp_domestic:12 hosp_office:8 lab:4 ambulance:12 kitchen:4', full='Kingsmere Infirmary', fullko='킹스미어 시립 병원')
_h('post', 'the post office', '우체국', (W, 241, 362, 1), '1905:80 1950:120 1975:110 1997:84', 'postman:26 sorter:12 post_clerk:9 lorry:2')
_h('telephones', 'the telephone exchange', '전화국', (O, 238, 367, 1), '1912:16 1935:50 1960:110 1975:130 1990:62 1997:42', 'operator:14 phone_eng:10 secretary:1',
   full='Kingsmere Telephones', fullko='킹스미어 전화국')
_h('police', 'the police', '경찰서', (O, 268, 312, 1), '1905:44 1950:62 1975:80 1997:78', 'constable:24 sergeant:5 detective:5 secretary:3')
_h('fire', 'the fire station', '소방서', (W, 241, 330, 1), '1905:14 1941:60 1948:36 1997:38', 'fireman:20')
_h('bank', 'Kingsmere Savings Bank', '킹스미어 저축은행', (O, 262, 356, 2), '1905:22 1950:38 1980:70 1997:62', 'bank_clerk:20 bank_manager:4 secretary:3 programmer:2')
_h('hartwell', 'Hartwell Insurance', '하트웰 보험', (O, 297, 322, 2), '1905:24 1950:60 1975:88 1997:52', 'insurance_clerk:18 insurance_agent:9 secretary:3 manager:3 programmer:2')
_h('courier', 'the Kingsmere Courier', '킹스미어 쿠리어 신문사', (O, 282, 334, 1), '1905:50 1950:74 1985:60 1997:40', 'reporter:9 printer_c:12 printer:9 secretary:2 photographer:2')
_h('radio', 'Radio Kingsmere', '라디오 킹스미어', (O, 260, 340, 1), '1976:16 1997:14', 'presenter:5 producer_r:4 secretary:1')
_h('direct', 'Meridian Direct', '메리디언 다이렉트 콜센터', (O, 395, 376, 3), '1993:20 1994:70 1996:120 1997:132', 'caller:52 team_lead:7 manager:2 programmer:2 security:2')
_h('meridian', 'the Meridian Line', '메리디언 해운', (O, 405, 384, 2), '1974:40 1990:52 1997:46', 'shipping_clerk:16 manager:3 secretary:2 seaman:9')
_h('halcyon', 'Halcyon Holidays', '핼시언 여행사', (O, 374, 364, 2), '1962:20 1980:50 1997:42', 'shipping_clerk:5 secretary:3 caller:8 manager:2 ferry_office:6')
_h('nightstar', 'Night Star Ferries', '나이트스타 페리', (O, 372, 282, 3), '1950:40 1972:120 1988:160 1997:104', 'ferry_hand:22 stewardess:16 ferry_office:9 seaman:5 manager:2 chef:3')
_h('quayside', 'Quayside Systems', '키사이드 시스템스', (O, 408, 366, 2), '1986:12 1990:34 1997:44', 'programmer:16 engineer_e:3 secretary:2 manager:2')
_h('hanbit', 'Hanbit Electronics', '한빛전자 유럽 사무소', (O, 418, 372, 1), '1991:9 1994:20 1997:26', 'exec_kr:7 engineer_e:3 shipping_clerk:4 secretary:2 interpreter:1')
_h('college', 'the Technical College', '기술 전문학교', (O, 258, 446, 2), '1911:14 1950:40 1975:84 1997:70', 'lecturer:20 secretary:3 caretaker_s:2 lab:1 dinner:3')
_h('biscuits', "Tolliver's biscuit works", '톨리버 과자 공장', (W, 222, 478, 4), '1924:80 1938:240 1955:400 1970:380 1980:290 1990:180 1997:134',
   'biscuit:40 oven:9 packer:14 fitter:4 lorry:4 manager:3 bookkeeper:2')
_h('orbit', 'the Orbit bottling plant', '오빗 음료 공장', (W, 243, 484, 3), '1958:50 1975:96 1997:62', 'bottling:22 lorry:5 fitter:2 storekeeper:3 manager:1')
_h('lusk', 'Lusk & Barr Engineering', '러스크 앤드 바 기계', (W, 292, 488, 5), '1905:120 1918:260 1932:110 1943:330 1960:280 1975:220 1985:130 1997:86',
   'machinist_e:22 toolmaker:5 fitter:12 storekeeper:3 draughtsman:3 bookkeeper:2 welder:5')
_h('marshend', 'Marsh End Components', '마시엔드 부품', (W, 352, 490, 5), '1962:90 1975:190 1990:130 1997:98', 'assembler:40 engineer_e:4 storekeeper:3 toolmaker:3 manager:2 secretary:2')
_h('chandler', 'Chandler Haulage', '챈들러 운송', (W, 361, 436, 4), '1905:40 1932:60 1970:84 1997:62', 'carter:20 lorry:24 mechanic:4 storekeeper:3 bus_office:2')
_h('garrod', 'Garrod & Sons, builders', '개러드 건설', (W, 268, 390, 2), '1905:90 1935:140 1950:150 1968:170 1981:90 1988:120 1992:60 1997:72',
   'bricklayer:9 carpenter:9 plumber:4 electrician:5 decorator:5 roofer:4 scaffolder:5 labourer:12 surveyor:2 bookkeeper:1')
_h('mill', "Nightingale's hosiery mill", '나이팅게일 편직 공장', (W, 300, 170, 1), '1910:90 1935:210 1955:230 1975:190 1988:120 1991:0', 'knitter:40 machinist:14 packer:8 fitter:3')
_h('bakhshi', "Bakhshi's clothing factory", '박시 봉제 공장', (W, 286, 172, 2), '1974:16 1985:60 1997:46', 'machinist:28 packer:4 storekeeper:2 manager:1')
_h('oxley', "Oxley's tobacco works", '옥슬리 담배 공장', (W, 304, 160, 1), '1905:180 1935:260 1960:240 1978:150 1983:0', 'tobacco:40 fitter:3 storekeeper:3 bookkeeper:2')
_h('tannery', 'the tannery', '무두질 공장', (W, 197, 147, 1), '1905:90 1935:70 1955:40 1959:0', 'tanner:20')
_h('ropeworks', 'the ropeworks', '밧줄 공장', (W, 325, 341, 1), '1905:80 1940:90 1955:50 1961:0', 'ropemaker:20')
_h('laundry', 'the Steam Laundry', '증기 세탁 공장', (W, 121, 365, 1), '1905:70 1935:90 1960:60 1979:0', 'laundress:20 carter:2')
_h('grand', 'the Grand Hotel', '그랜드 호텔', (W, 328, 113, 1), '1905:90 1935:110 1955:80 1980:60 1997:66',
   'hotel_recep:5 chambermaid:12 hotel_porter:4 waiter:9 chef:4 kitchen:4 barman:2 manager:1')
_h('asteria', 'the Asteria', '아스테리아 호텔', (W, 327, 107, 1), '1935:50 1960:40 1985:26 1997:32', 'hotel_recep:3 chambermaid:6 waiter:5 chef:2 kitchen:2 barmaid:2')
_h('pier', 'the pier', '부두 놀이터', (('news', 'cafe', 'works'), 318, 78, 3), '1905:50 1935:80 1960:80 1985:40 1997:52', 'pier_hand:9 ride:7 arcade:9 waiter:2 musician:2')
_h('theatre', 'the Halcyon Theatre', '핼시언 극장', (('shop', 'pub', 'office', 'works'), 239, 347, 1), '1905:40 1950:34 1975:24 1997:26', 'stagehand:5 wardrobe:2 box_office:3 usher:4 manager:1 musician:3')
_h('sovereign', 'the Sovereign cinema', '소버린 극장', (('shop', 'office', 'works'), 210, 180, 1), '1936:44 1955:40 1980:14 1997:18', 'usher:6 projection:2 box_office:3 manager:1')
_h('rovers', 'City Rovers', '시티 로버스', (('home', 'cafe', 'works'), 40, 172, 1), '1912:20 1950:34 1997:36', 'footballer:18 groundsman:2 box_office:2 manager:1 secretary:1')
_h('museum', 'the Museum of Kingsmere', '킹스미어 박물관', (('shop', 'office', 'works', 'pub'), 214, 306, 1), '1905:6 1950:10 1997:12', 'curator:3 museum_att:5 secretary:1')
_h('library', 'the City Library', '시립 도서관', (('home',), 241, 158, 1), '1905:8 1950:16 1997:18', 'librarian:9 museum_att:2')
_h('baths', 'the Baths', '배스하우스 로드 수영장', (('home',), 247, 135, 1), '1905:12 1950:18 1997:20', 'baths:9 box_office:2 stoker:2')
_h('minster', 'the Minster', '대성당', (('church',), 172, 278, 3), '1905:22 1950:18 1997:16', 'clergy:4 verger:2 organist:1 secretary:1 caretaker_s:1', faith='church')
_h('water', 'the waterworks', '정수장', (('works', 'home', 'cafe'), 40, 238, 1), '1905:40 1950:46 1997:24', 'water_eng:8 fitter:2 labourer:1')
_h('coast', 'the coast radio station', '해안 무선국', (('home', 'cafe', 'works'), 40, 98, 1), '1908:6 1950:16 1997:10', 'radio_op:9')
_h('coastguard', 'the coastguard', '해안경비대', (('cafe', 'works', 'home'), 336, 122, 1), '1905:12 1950:12 1997:13', 'coastguard:9 lifeboat:2')
_h('mission', "the Seamen's Rest", '선원 쉼터', (W, 296, 279, 1), '1905:6 1950:8 1997:6', 'clergy:1 warden_h:1 kitchen:2')
_h('belvedere', 'Belvedere House', '벨비디어 요양원', (('home',), 100, 26, 1), '1966:16 1985:30 1997:34', 'care:16 warden_h:1 chef:1 charwoman:3 nurse:3')
_h('larchmount', 'Larchmount', '라치마운트 요양원', (('home',), 44, 432, 1), '1974:14 1997:24', 'care:12 warden_h:1 chef:1 charwoman:2')
_h('regal_cars', 'Regal Cars', '리걸 택시', (('shop', 'pub', 'cafe', 'works'), 250, 268, 1), '1948:12 1975:30 1997:44', 'taxi:22 controller:4')
_h('portcullis', 'Portcullis Security', '포트컬리스 경비', (O, 300, 302, 1), '1966:12 1985:26 1997:40', 'security:22 controller:1')
_h('brightside', 'Brightside Cleaning', '브라이트사이드 청소', (O, 302, 296, 1), '1964:20 1985:50 1997:58', 'charwoman:36 manager:1')
_h('dairy', 'Fernley Dairy', '펀리 우유', (W, 210, 352, 1), '1905:26 1950:48 1975:40 1997:24', 'milkman:14 bottling:4 bookkeeper:1')
# ---- schools
_PRIMARY = 'infant:7 teacher:4 head:1 caretaker_s:1 dinner:4'
_h('provost', 'Provost Street School', '프로보스트 스트리트 초등학교', (('school',), 93, 347, 1), '1905:16 1950:18 1997:18', _PRIMARY, ages=(5, 11))
_h('tern', 'Tern Street School', '턴 스트리트 초등학교', (('school',), 57, 25, 1), '1936:14 1997:18', _PRIMARY, ages=(5, 11))
_h('northfield', 'Northfield School', '노스필드 초등학교', (('works', 'home', 'shop'), 196, 408, 1), '1905:12 1950:14 1997:16', _PRIMARY, ages=(5, 11))
_h('stagnes', 'St Agnes School', '세인트애그니스 초등학교', (('works', 'home'), 128, 168, 1), '1905:12 1950:16 1997:18', _PRIMARY, ages=(5, 11))
_h('inkerman', 'Inkerman Street School', '잉커먼 스트리트 초등학교', (('works', 'home'), 262, 118, 1), '1905:16 1950:16 1997:18', _PRIMARY, ages=(5, 11))
_h('minster_school', 'the Minster School', '민스터 스쿨', (('school',), 190, 352, 1), '1905:18 1950:26 1997:38', 'teacher:16 head:1 caretaker_s:1 dinner:3 secretary:1', ages=(11, 18), grammar=True)
_h('alder', 'Alder Road School', '올더 로드 중등학교', (('works',), 57, 454, 1), '1934:20 1950:26 1997:36', 'teacher:16 head:1 caretaker_s:1 dinner:4 secretary:1 lab:1', ages=(11, 16))
_h('kingsway', 'Kingsway High', '킹스웨이 중등학교', (('school',), 239, 42, 1), '1968:36 1997:44', 'teacher:18 head:1 caretaker_s:1 dinner:4 secretary:1 lab:1', ages=(11, 18))
# ---- places of worship and their houses, in whatever building they found
_h('starofsea', 'Our Lady Star of the Sea', '바다의 별 성모 성당', (WO, 300, 290, 1), '1905:3 1997:3', 'clergy:2 charwoman:1', faith='catholic')
_h('chapel', 'the chapel on Chapel Road', '채플 로드 감리교회', (WO+('home',), 246, 178, 1), '1905:2 1997:2', 'clergy:1 caretaker_s:1', faith='chapel')
_h('mosque', 'the mosque on Gladstone Road', '글래드스턴 로드 모스크', (W, 292, 160, 1), '1971:1 1997:2', 'imam:1 caretaker_s:1', faith='muslim')
_h('gurdwara', 'the gurdwara on Palmerston Road', '파머스턴 로드 구르드와라', (W, 298, 148, 1), '1967:1 1997:2', 'granthi:1 caretaker_s:1', faith='sikh')
_h('synagogue', "the synagogue in Saddler's Row", '새들러스 로 회당', (('office', 'pub', 'shop'), 305, 303, 1), '1905:1 1997:1', 'clergy:1', faith='jewish')
_h('livingstone', 'the Church of the Living Stone', '리빙 스톤 교회', (W, 290, 150, 1), '1961:1 1997:1', 'clergy:1', faith='pentecostal')

SMALL = [
    ('{s} & Sons, sailmakers', '{s} 돛 공방', 'wharf', 'sailmaker:3 machinist:1', 1), ('J. Tarn, boatbuilder', 'J. 탄 목선 공방', 'wharf', 'boatbuilder:4', 1),
    ('{s} Marine Engines', '{s} 선박 엔진', 'wharf', 'mechanic:3 fitter:1 bookkeeper:1', 2), ('{s} Joinery', '{s} 목공소', 'wharf', 'carpenter:4 bookkeeper:1', 3),
    ('{s} Print', '{s} 인쇄', 'wharf', 'printer:3 secretary:1', 2), ('Warehouse 9', '웨어하우스 나인', 'wharf', 'barman:3 barmaid:2 security:2 musician:2', 1),
    ('the Net Loft studios', '넷 로프트 작업실', 'wharf', 'artist:4 potter:2 photographer:1', 1), ('{s} Upholstery', '{s} 천갈이', 'wharf', 'carpenter:2 machinist:2', 2),
    ('{s} Tyres', '{s} 타이어', 'wharf works', 'mechanic:3', 3), ('{s} Motors', '{s} 자동차 정비', 'wharf works terrace city', 'mechanic:4 bookkeeper:1', 8),
    ('{s} Scrap Metals', '{s} 고철', 'works port', 'scrap:1 labourer:3 lorry:1', 2), ('{s} Plumbing', '{s} 배관', 'terrace works wharf', 'plumber:4', 5),
    ('{s} Electrical', '{s} 전기 공사', 'terrace works wharf', 'electrician:4', 4), ('{s} Roofing', '{s} 지붕 공사', 'works wharf', 'roofer:4 scaffolder:2', 3),
    ('{s} Self Storage', '{s} 보관 창고', 'works port wharf', 'storekeeper:3 security:1', 2), ('{s} Timber', '{s} 목재', 'port works wharf', 'storekeeper:4 lorry:1', 2),
    ('{s} Steel Stockholders', '{s} 철강 자재', 'port works', 'storekeeper:4 lorry:2 bookkeeper:1', 2), ('{s} Freight', '{s} 화물 대리점', 'port docklands', 'shipping_clerk:5 lorry:3', 5),
    ('{s} & Co., shipping agents', '{s} 해운 대리점', 'docklands city port', 'shipping_clerk:5 secretary:1', 4),
    ('{s} & Partners, accountants', '{s} 회계 사무소', 'city docklands station', 'accountant:4 bookkeeper:2 secretary:1', 4),
    ('{s} Architects', '{s} 건축 사무소', 'city docklands', 'architect:3 secretary:1', 2), ('{s} Surveyors', '{s} 측량 사무소', 'city station', 'surveyor:3 secretary:1', 2),
    ("Dr {s}'s surgery", '{s} 의원', 'city station', 'gp:2 recep_dr:2 nurse:1', 4), ('{s} Dental Practice', '{s} 치과', 'city station', 'dentist:2 dental_n:2 recep_dr:1', 3),
    ('{s} Veterinary Surgeons', '{s} 동물 병원', 'terrace station city', 'vet:2 recep_dr:1', 1), ('{s} Staff Bureau', '{s} 직업소개소', 'city station', 'secretary:3 manager:1', 2),
    ('{s} School of Motoring', '{s} 운전 학원', 'city terrace station', 'driving_i:4', 2), ('{s} & Daughter, funeral directors', '{s} 장의사', 'terrace city', 'undertaker:3 secretary:1', 2),
    ('{s} Inquiries', '{s} 조사 사무소', 'city station', 'detective_p:1 secretary:1', 1), ('{s} Bookmakers', '{s} 마권 판매소', 'city terrace', 'bookmaker:3', 3),
    ('{s} Asset Management', '{s} 자산 운용', 'docklands', 'accountant:4 secretary:2 manager:2', 3), ('{s} Design', '{s} 디자인', 'docklands city', 'artist:3 secretary:1', 3),
    ('{s} Dance Studio', '{s} 무용 교습소', 'city terrace', 'teacher:2', 1), ('{s} Foods', '{s} 식품', 'works port', 'packer:8 lorry:2 manager:1', 4),
    ('{s} Plastics', '{s} 플라스틱', 'works', 'assembler:8 fitter:1 manager:1', 4), ('{s} Metal Finishing', '{s} 금속 도금', 'works', 'machinist_e:5 storekeeper:1', 3),
    ('{s} Transport', '{s} 운송', 'works port', 'lorry:5 mechanic:1', 4), ('{s} Bakery', '{s} 빵 공장', 'works', 'baker_b:6 packer:3 lorry:1', 1)]

# trade: Korean word for the shop | English word for it | staff and their titles | days open (Monday first, - closed) | from | to
TRADES = {}
for row in """
outfitter|옷가게|outfitter's|shopkeeper assistant:3|MTWTFS-|9|17.5
cafe|카페|cafe|shopkeeper waiter:2 kitchen:1|MTWTFSS|8|17
baker|빵집|baker's|shopkeeper baker_b:2 assistant:2|MTWTFS-|7.5|17
butcher|정육점|butcher's|shopkeeper butcher_a:2|MTWTFS-|8|17
records|음반 가게|record shop|shopkeeper assistant:2|MTWTFS-|9.5|17.5
bank|은행 지점|bank branch|bank_manager bank_clerk:4|MTWTF--|9.5|16.5
curry|인도 음식점|restaurant|shopkeeper chef:1 waiter:2 kitchen:1|MTWTFSS|12|23.5
travel|여행사|travel agent's|manager_shop assistant:2|MTWTFS-|9|17.5
pub|술집|pub|landlord barmaid:2 barman:1|MTWTFSS|11|23
tailor|양복점|tailor's|shopkeeper machinist:1|MTWTFS-|9|17.5
books|서점|bookshop|shopkeeper assistant:1|MTWTFS-|9.5|17.5
chinese|중국 음식점|Chinese takeaway|shopkeeper chef:1 kitchen:1|M-WTFSS|12|23.5
leather|가죽 공방|leather shop|shopkeeper assistant:1|MTWTFS-|9|17.5
chandler|선구점|ship chandler's|shopkeeper assistant:1|MTWTFS-|8.5|17
chemist|약국|chemist's|manager_shop assistant:2|MTWTFS-|9|17.5
jeweller|보석상|jeweller's|shopkeeper assistant:1|MTWTFS-|9.5|17
hardware|철물점|ironmonger's|shopkeeper assistant:1|MTWTFS-|8.5|17.5
shoes|신발 가게|shoe shop|manager_shop assistant:2|MTWTFS-|9|17.5
cleaner|세탁소|dry cleaner's|shopkeeper laundress:1|MTWTFS-|8|17.5
furnisher|가구점|furniture shop|manager_shop assistant:2|MTWTFS-|9|17.5
pianos|피아노 가게|piano shop|shopkeeper|-TWTFS-|10|17
greengrocer|채소 가게|greengrocer's|shopkeeper assistant:1|MTWTFS-|7.5|17.5
chippy|피시 앤드 칩스 가게|chip shop|shopkeeper kitchen:2 assistant:1|MTWTFS-|11.5|23
repairs|수리점|repair shop|shopkeeper|MTWTFS-|9|17.5
antiques|골동품점|antiques shop|shopkeeper|-TWTFS-|10|17
florist|꽃집|florist's|shopkeeper assistant:1|MTWTFS-|8.5|17.5
toys|장난감 가게|toyshop|shopkeeper assistant:1|MTWTFS-|9|17.5
deli|식료품점|delicatessen|shopkeeper assistant:1|MTWTFS-|8.5|18
cakes|제과점|cake shop|shopkeeper baker_b:1 assistant:1|-TWTFSS|8|17
optician|안경점|optician's|shopkeeper assistant:1|MTWTFS-|9|17.5
video|비디오 대여점|video shop|shopkeeper assistant:2|MTWTFSS|11|21.5
fabric|옷감 가게|fabric shop|shopkeeper assistant:1|MTWTFS-|9.5|17.5
ices|아이스크림 가게|ice-cream parlour|shopkeeper assistant:1|MTWTFSS|10.5|18
maps|지도 가게|map shop|shopkeeper|-TWTFS-|10|17
dairy|우유 가게|dairy shop|shopkeeper assistant:1|MTWTFS-|7|17
solicitor|법률 사무소|solicitor's|solicitor legal_sec:2|MTWTF--|9|17.5
electrical|전파사|wireless and television shop|shopkeeper assistant:1|MTWTFS-|9|17.5
photo|사진관|photographer's|photographer assistant:1|MTWTFS-|9|17.5
gallery|화랑|gallery|shopkeeper|--WTFSS|10.5|17
insurance|보험 대리점|insurance office|manager_shop insurance_clerk:2|MTWTF--|9|17.5
estate_agent|부동산|estate agent's|manager_shop estate_neg:2|MTWTFS-|9|17.5
wool|털실 가게|wool shop|shopkeeper|MTWTFS-|9|17.5
cycles|자전거 가게|cycle shop|shopkeeper mechanic:1|MTWTFS-|9|17.5
newsagent|신문 가게|newsagent's|shopkeeper assistant:1|MTWTFSS|5.5|18.5
bistro|비스트로|bistro|shopkeeper chef:1 waiter:2|-TWTFSS|11.5|23
grocer|생협|Co-op|manager_shop assistant:4|MTWTFSS|8|20
cinema_shop|영화 포스터 가게|film poster shop|shopkeeper|MTWTFS-|10|18
printer|인쇄소|printer's|shopkeeper printer:2|MTWTF--|8.5|17.5
tackle|낚시용품점|tackle shop|shopkeeper|MTWTFSS|7|17
cobbler|구두 수선점|cobbler's|shopkeeper|MTWTFS-|8.5|17.5
hair|미용실|hair salon|shopkeeper hairdresser:3|-TWTFS-|9|18
second_hand|헌 옷 가게|second-hand clothes shop|shopkeeper assistant:1|MTWTFS-|10|17.5
""".strip().split('\n'):
    r = row.split('|')
    TRADES[r[0]] = dict(ko=r[1], en=r[2], staff=[(a, int(b or 1)) for a, _, b in (q.partition(':') for q in r[3].split())],
                        days=[c != '-' for c in r[4]], a=float(r[5]), b=float(r[6]))
