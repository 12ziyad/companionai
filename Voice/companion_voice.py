"""Local Tiffany conversation. Only opens the microphone when started interactively."""
import argparse
import asyncio
import base64
from collections import deque
import json
import os
from pathlib import Path
import socket
import sys
import time
import uuid
import wave

import numpy as np
from aws_sdk_bedrock_runtime import AsyncBedrockRuntimeClient, AsyncBedrockRuntimeConfig
from aws_sdk_bedrock_runtime.models import BidirectionalInputPayloadPart, InvokeModelWithBidirectionalStreamInputChunk
from smithy_http.aio.crt import AWSCRTHTTPClient

FRAME=320
RATE=16000
OUT=24000
OUTPUT_BLOCK=OUT//50*2
SYSTEM=("You are Danielle, an outgoing, attentive AI companion in a sunny apartment. "
        "Speak warmly in short turns. Allow pauses. Do not invent a relationship history. "
        "If asked to sit, stand or take a walk, acknowledge it briefly.")
class Performance:
    def __init__(self, port):
        self.socket=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        self.address=("127.0.0.1",port)
        self.audio=bytearray()
        self.user_until=0.
        self.action=""
        self.action_id=0
        self.block_index=0
        self.tail_blocks=0
        self.playback_started=False
        self.audio_complete=False

    def cut_reply(self):
        self.audio.clear()
        self.playback_started=False
        self.audio_complete=False
        self.tail_blocks=0
        self.block_index=0
        self.send({'voiceReset':True})

    def playback_block(self):
        if len(self.audio)<OUTPUT_BLOCK and not self.tail_blocks:
            return
        if self.audio:
            pcm=bytes(self.audio[:OUTPUT_BLOCK]).ljust(OUTPUT_BLOCK,b'\0')
            del self.audio[:OUTPUT_BLOCK]
        else:
            pcm=bytes(OUTPUT_BLOCK)
            self.tail_blocks-=1
        self.send({'pcm':base64.b64encode(pcm).decode('ascii'),'index':self.block_index})
        self.block_index+=1
        if self.tail_blocks==0 and not self.audio and self.playback_started:
            # A network gap is only an endpoint after the provider closes this audio content.
            if self.audio_complete:
                self.send({'voiceTail':True})
                self.playback_started=False
    def tick(self, raw):
        pcm=np.frombuffer(raw,dtype='<i2').astype(float)/32768.
        rms=float(np.sqrt(np.mean(pcm*pcm))) if pcm.size else 0
        bands=np.abs(np.fft.rfft(pcm*np.hanning(len(pcm)))) if pcm.size else np.zeros(3)
        freqs=np.fft.rfftfreq(len(pcm),1/OUT) if pcm.size else np.zeros(3)
        total=float(bands.sum())+1e-6
        low=float(bands[(freqs>200)&(freqs<800)].sum())/total
        high=float(bands[freqs>2700].sum())/total
        level=min(1.,max(0.,rms-.005)*7)
        self.send(dict(talking=level>.025, listening=time.monotonic()<self.user_until,
                       jaw=level,round=low*level,wide=level*(1-low),sibilant=high*level))
    def send(self, state):
        state.update(action=self.action,serial=self.action_id)
        self.socket.sendto(json.dumps(state).encode(),self.address)
    def transcript(self, text):
        s=text.casefold()
        for action, phrases in [('sit',('sit down','take a seat','have a seat')),('walk',('walk around','take a walk','go for a walk')),('stand',('stand up','get up')),('amused',('that was hilarious','laugh with me','that made me laugh')),('concern',("i'm worried","i am worried","i feel sad","i'm upset")),('serious',('something serious','serious question','this is serious','important to me','can we talk seriously')),('thinking',('what do you think','help me figure','think about')),('surprise',("you won't believe","guess what"))]:
            if any(p in s for p in phrases):
                self.action=action;self.action_id+=1;break

async def run(args):
    region=os.getenv('AWS_REGION') or 'us-east-1'
    cfg=await AsyncBedrockRuntimeConfig.resolve(region=region,transport=AWSCRTHTTPClient())
    stage=Performance(args.port)
    finished=asyncio.Event()
    outbuf=bytearray()
    async with AsyncBedrockRuntimeClient(config=cfg) as client:
        stream=await client.invoke_model_with_bidirectional_stream(model_id='amazon.nova-2-sonic-v1:0')
        prompt,system,user=[str(uuid.uuid4()) for _ in range(3)]
        async def send(name, **fields):
            payload=json.dumps({'event':{name:fields}}).encode()
            await stream.input_stream.send(InvokeModelWithBidirectionalStreamInputChunk(value=BidirectionalInputPayloadPart(bytes_=payload)))
        async def endpoint():
            _, output=await stream.await_output()
            roles={}
            caption_parts={}
            async for item in output:
                payload=json.loads(item.value.bytes_ or b'{}').get('event',{})
                if 'contentStart' in payload:
                    head=payload['contentStart']
                    key=head.get('contentId') or head.get('contentName')
                    roles[key]=head.get('role')
                    if head.get('role')=='ASSISTANT' and head.get('type')=='TEXT':
                        fields=json.loads(head.get('additionalModelFields') or '{}')
                        if fields.get('generationStage')=='SPECULATIVE':
                            frame=stage.block_index+(len(stage.audio)+OUTPUT_BLOCK-1)//OUTPUT_BLOCK if args.unreal_playback else 0
                            caption_parts[key]=(frame,[])
                if 'audioOutput' in payload:
                    chunk=base64.b64decode(payload['audioOutput']['content']);stage.audio.extend(chunk)
                    stage.playback_started=True;stage.audio_complete=False;stage.tail_blocks=0
                    if args.input:outbuf.extend(chunk)
                if 'textOutput' in payload:
                    msg=payload['textOutput']; content=msg.get('content','')
                    key=msg.get('contentId') or msg.get('contentName')
                    if roles.get(key)=='USER':stage.transcript(content)
                    if key in caption_parts and not content.lstrip().startswith('{'):
                        caption_parts[key][1].append(content)
                    if 'interrupted' in content and content.strip().startswith('{'):stage.cut_reply()
                if 'contentEnd' in payload:
                    end=payload['contentEnd']
                    key=end.get('contentId') or end.get('contentName')
                    roles.pop(key,None)
                    pending_caption=caption_parts.pop(key,None)
                    if pending_caption and end.get('stopReason')!='INTERRUPTED':
                        frame,parts=pending_caption
                        text=''.join(parts).strip()
                        if text:stage.send({'caption':text[:900],'captionFrame':frame})
                    if end.get('stopReason')=='INTERRUPTED':
                        caption_parts.clear()
                        stage.cut_reply()
                        if args.input:outbuf.clear()
                    elif end.get('type')=='AUDIO' and stage.playback_started:
                        stage.audio_complete=True;stage.tail_blocks=12
                        if args.input and outbuf and end.get('stopReason')=='END_TURN' and offset>=len(raw):
                            finished.set()
                if 'completionEnd' in payload and stage.playback_started:
                    stage.audio_complete=True;stage.tail_blocks=12
                if args.input and outbuf and 'completionEnd' in payload:finished.set()
        async with stream:
            await send('sessionStart',inferenceConfiguration=dict(maxTokens=384,temperature=.65,topP=.9))
            audio=dict(mediaType='audio/lpcm',sampleSizeBits=16,channelCount=1,encoding='base64',audioType='SPEECH')
            await send('promptStart',promptName=prompt,textOutputConfiguration={'mediaType':'text/plain'},audioOutputConfiguration=dict(audio,sampleRateHertz=OUT,voiceId='tiffany'))
            await send('contentStart',promptName=prompt,contentName=system,type='TEXT',role='SYSTEM',interactive=True,textInputConfiguration={'mediaType':'text/plain'})
            await send('textInput',promptName=prompt,contentName=system,content=SYSTEM)
            await send('contentEnd',promptName=prompt,contentName=system)
            await send('contentStart',promptName=prompt,contentName=user,type='AUDIO',role='USER',interactive=True,audioInputConfiguration=dict(audio,sampleRateHertz=RATE))
            listener=asyncio.create_task(endpoint())
            mic=None; speaker=None; pending=deque(maxlen=30)
            if args.input:
                with wave.open(args.input,'rb') as f:
                    assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(RATE,2,1)
                    raw=f.readframes(f.getnframes())
                offset=0
            else:
                import sounddevice as sd
                def capture(data,frames,clock,status):
                    pending.append(bytes(data))
                def playback(data,frames,clock,status):
                    count=frames*2
                    part=bytes(stage.audio[:count]);del stage.audio[:count]
                    data[:]=part.ljust(count,b'\0');stage.tick(data)
                mic=sd.RawInputStream(samplerate=RATE,channels=1,dtype='int16',blocksize=FRAME,callback=capture)
                if not args.unreal_playback:
                    speaker=sd.RawOutputStream(samplerate=OUT,channels=1,dtype='int16',blocksize=480,callback=playback)
            try:
                if mic:mic.start()
                if speaker:speaker.start()
                began=time.monotonic()
                next_output=began
                while not finished.is_set() or (args.unreal_playback and stage.playback_started):
                    if listener.done():
                        await listener
                        if not (args.unreal_playback and stage.playback_started):break
                    now=time.monotonic()
                    if args.unreal_playback and now>=next_output:
                        stage.playback_block()
                        stage.send({'listening':now<stage.user_until})
                        next_output=max(now-.02,next_output)+.02
                    if args.input:
                        part=raw[offset:offset+FRAME*2].ljust(FRAME*2,b'\0');offset+=FRAME*2
                        if time.monotonic()-began>30:raise TimeoutError('No completed voice reply within 30 seconds')
                    else:
                        if not pending:await asyncio.sleep(.005);continue
                        part=pending.popleft()
                        pcm=np.frombuffer(part,dtype='<i2').astype(float)
                        if np.mean(pcm*pcm)>650**2:stage.user_until=time.monotonic()+.24
                    if not finished.is_set():
                        await send('audioInput',promptName=prompt,contentName=user,content=base64.b64encode(part).decode())
                    if args.input:await asyncio.sleep(FRAME/RATE)
                await send('contentEnd',promptName=prompt,contentName=user)
                await send('promptEnd',promptName=prompt);await send('sessionEnd')
                await stream.input_stream.close()
                await asyncio.wait_for(asyncio.shield(listener),10)
            finally:
                if mic:mic.close()
                if speaker:speaker.close()
                listener.cancel()
                await asyncio.gather(listener,return_exceptions=True)
                stage.send(dict(talking=False,listening=False,jaw=0,round=0,wide=0,sibilant=0))
    if args.input:
        if not outbuf:raise RuntimeError('No audio returned')
        with wave.open(str(args.output),'wb') as f:
            f.setparams((1,2,OUT,0,'NONE',''));f.writeframes(outbuf)
        print(f'Tiffany returned {len(outbuf)/(2*OUT):.2f}s of audio')
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--input');parser.add_argument('--output',default='reply.wav');parser.add_argument('--port',type=int,default=39148)
    parser.add_argument('--unreal-playback',action='store_true',help='Play the solved voice and face together inside Unreal')
    args=parser.parse_args()
    try:asyncio.run(run(args))
    except (KeyboardInterrupt, asyncio.CancelledError):pass
    except Exception as e:
        # Keep provider identifiers out of the local UI and transcript.
        message=str(e).lower()
        kind='AccessDenied' if ('authorized' in message or 'denied' in message or 'denied' in type(e).__name__.lower()) else type(e).__name__
        print('Voice session failed:',kind,file=sys.stderr)
        Performance(args.port).send({'error':kind})
        sys.exit(1)

