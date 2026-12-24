"""Pack offline CC0 vocal recordings into optional trr_city/rewind.snd.
Pass a directory containing the source WAVs, mono 24 kHz 16-bit, named by
Freesound ID. Write the output to the second argument. No network required.
"""
import array
import math
import struct
import sys
import wave
from pathlib import Path

# https://freesound.org/people/{author}/sounds/{id}/  CC0 1.0
credits = {196721:'PaulMorek',555416:'tonsil5',204821:'Ezcah',740007:'drdock',
           257709:'vmgraw',257710:'vmgraw',682137:'HenKonen',
           238644:'mvVoiceActing',347349:'mvVoiceActing',813270:'qubodup'}
# Clip to the intake, attack or release, not a loop of the full performance.
groups = {
    'rw_fhunt': [(238644,0,1.92),(238644,2,3.8),(238644,23.8,26.66)],
    'rw_frush': [(347349,1.9,3.25),(238644,9.14,10.73),(347349,6.79,8.12)],
    'rw_fpain': [(347349,8.32,9.03),(347349,3.52,4.59),(347349,5.32,6.36)],
    'rw_fdown': [(347349,10.57,12.3),(238644,11.16,12.98),(238644,21.77,23.71)],
    'rw_hunt': [(196721,.21,2.93),(813270,14.12,16.54),(555416,1.28,2.69)],
    'rw_rush': [(740007,0,.85),(555416,.02,1.02),(204821,0,.99)],
    'rw_pain': [(257709,.157,.82),(257710,.4,1.35),(682137,.011,.82)],
    'rw_down': [(204821,.24,2.54),(196721,1.45,3.83),(555416,.28,2.67)]
}
def sample(folder,source,begin,end):
    assert source in credits
    with wave.open(str(folder/(str(source)+'.wav')),'rb') as wav:
        assert (wav.getnchannels(),wav.getframerate(),wav.getsampwidth())==(1,24000,2)
        wav.setpos(round(begin*24000))
        data=array.array('h',wav.readframes(round((end-begin)*24000)))
    if sys.byteorder!='little':data.byteswap()
    mean=sum(data)/len(data)
    rms=math.sqrt(sum((v-mean)**2 for v in data)/len(data))
    gain=min(25800/max(abs(v-mean) for v in data),4820/rms)
    for i,v in enumerate(data):
        u=min(1.,i/320,(len(data)-i-1)/2400)
        data[i]=round((v-mean)*gain*u*u*(3-2*u))
    if sys.byteorder!='little':data.byteswap()
    return data.tobytes()

def pack(folder,output):
    count=sum(map(len,groups.values()))
    table=bytearray(struct.pack('<8s6I',b'TRCSND01',len(groups),count,0,0,0,0))
    offset=32+len(groups)*56+count*32
    clips=bytearray()
    audio=bytearray()
    for name,takes in groups.items():
        table+=struct.pack('<24sII4fII',name.encode(),len(clips)//32,len(takes),.82,3.,24.,.019,0,0)
        for take in takes:
            buf=sample(folder,*take)
            clips+=struct.pack('<IIIIQfI',24000,len(buf)//2,0,len(buf),offset+len(audio),1.,0)
            audio+=buf
    output.write_bytes(table+clips+audio)
if __name__=='__main__':
    pack(Path(sys.argv[1]),Path(sys.argv[2]))
