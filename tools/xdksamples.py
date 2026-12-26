"""Build Venom's copies of two XDK samples from your own XDK.

Prey's sound code links two pieces of Microsoft sample code, each with small changes by Venom:

    XactCustomDSPEffects/PeakMeterEffect.{h,cpp}     meters each voice, for lip sync
    XAudioWavebankStream/CWavebankStream.{h,cpp}     streams a wave bank from the disc

The samples are not part of this repo. This script copies them from the XDK's samples folder to
build/xdksamples and applies Venom's changes, found by comparing the retail functions with the
sample's. tools/cc.py has build/xdksamples on its include path; config/files_engine.txt lists the
two generated .cpp files.

Samples folder: $PREY360_XDK_SAMPLES, else Source/Samples in the XDK, else
../xdk2732/samples/XDK/Source/Samples next to the repo.

Usage: python tools/xdksamples.py
"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xdk

OUT = os.path.join(xdk.ROOT, "build", "xdksamples")

PRECOMPILED = '#include "../../src/idlib/precompiled.h"\n#pragma hdrstop\n'
# The wave bank keeps the sample's includes, with idlib's behind them (its strcmp macros must not reach <vector>), and has no precompiled header:
# retail has copies of DOOM_TO_METERS (0x8205CB4C, behind PeakMeterEffect's constant) and METERS_TO_DOOM (0x829C6364) where this object's data
# stands, and <vector>'s "unknown" (0x820E7B40) between the tables of xboxmath.h and xgraphics.h
IDLIB = '#include <xgraphics.h>\n#include "../../src/idlib/precompiled.h"\n'

# file -> [(regex, replacement, how many times it must match)]
EDITS = {
    "PeakMeterEffect.h": [
        (r'#include "AtgUtil\.h"\n', "", 1),
    ],
    "PeakMeterEffect.cpp": [
        (r'#include "PeakMeterEffect\.h"\n', lambda m: PRECOMPILED + m.group(0), 1),
        (r"ATG::FatalError\(", "common->FatalError(", 2),
    ],
    "CWavebankStream.h": [
        # one stream per wave bank, two seconds of buffer
        (r"(MAX_STREAMVOICE = )8;", r"\g<1>1;", 1),
        (r"(STREAMBUFFERINGSIZE = MAX_STREAMVOICE \* )1;", r"\g<1>2;", 1),
        # the voice pointer comes first
        (r"( +DWORD +m_dwStatus;\n)( +IXAudioSourceVoice\* m_pSourceVoice;[^\n]*\n)", r"\2\1", 1),
        # XENON: the read buffer is physical memory (name UNVERIFIED)
        (r"( +DWORD +m_dwFlags\[ MAX_STREAMVOICE \];\n)", r"\1    BYTE *          m_pPhysicalBuffer;\n", 1),
    ],
    "CWavebankStream.cpp": [
        (r"#include <AtgUtil\.h>\n", "", 1),
        (r'#include "CWavebankStream\.h"\n', lambda m: m.group(0) + IDLIB, 1),
        (r"BYTE g_ReadBuffer\[[^\n]*\n", "", 1),
        (r'ATG::FatalError\( "Error opening Wavebank file\\n" \);(\n\n    // Initialize Read)',
         r'common->Printf( "Error Priming wavebank opening Wavebank file\\n" );\1', 1),
        (r"ATG::FatalError\(", "common->Error(", None),
        (r"ATG::DebugSpew\(", "common->Printf(", 2),
        (r"(    m_dwNumStreamVoice = 0;\n)", r"\1    m_pPhysicalBuffer = NULL;\n", 1),
        # Open: physical memory, threads with a higher priority, and the one voice made at once
        (r"(    for\( int i = 0; i < MAX_STREAMVOICE; \+\+i \)\n    \{\n        m_pReadBuffer\[ i \] = )"
         r"&g_ReadBuffer\[ i \]\[ 0 \];",
         r"    m_pPhysicalBuffer = (BYTE *)XPhysicalAlloc( READBUFFER_SIZE * MAX_STREAMVOICE, MAXULONG_PTR, 64, PAGE_READWRITE );\n"
         r"\1m_pPhysicalBuffer + i * READBUFFER_SIZE;", 1),
        (r"CreateThread\( NULL, 0, ", "CreateThread( NULL, 0x8000, ", 2),
        (r"SetThreadPriority\( m_hReadThread, [A-Z_]+ \);",
         "if( !m_hReadThread )\n        GetLastError();\n    SetThreadPriority( m_hReadThread, THREAD_PRIORITY_ABOVE_NORMAL );", 1),
        (r"SetThreadPriority\( m_hPacketThread, [A-Z_]+ \);",
         "SetThreadPriority( m_hPacketThread, THREAD_PRIORITY_ABOVE_NORMAL );\n\n"
         "    if( m_StreamVoice[ 0 ].GetStatus() == STREAM_UNINITIALIZED )\n    {\n"
         "        m_StreamVoice[ 0 ].Initialize( this, 0, 0 );\n        PrimeSound( 0 );\n    }", 1),
        (r"DeleteCriticalSection\( &m_CsRingBuffer \);",
         "if( m_pPhysicalBuffer )\n        XPhysicalFree( m_pPhysicalBuffer );", 1),
        # GetFormat: XMA instead of a refusal, and one chain of tests with the assignments in each branch
        (r"        // Only PCM is supported now\n"
         r"        if\( (m_pWavebankData->CompactFormat|m_pDataEntry\[ dwEntry \]\.Format)\.wFormatTag != "
         r"WAVEBANKMINIFORMAT_TAG_PCM \)\n            return S_FALSE;\n.*?"
         r"        else\n            return S_FALSE;\n\s*pFormat->SampleRate = [^\n]*\n        pFormat->ChannelCount = [^\n]*\n",
         r"        if( \1.wFormatTag == WAVEBANKMINIFORMAT_TAG_XMA )\n        {\n"
         r"            pFormat->SampleType = XAUDIOSAMPLETYPE_XMA;\n"
         r"            pFormat->NumStreams = 1;\n"
         r"            pFormat->Stream[ 0 ].ChannelCount = \1.nChannels;\n"
         r"            pFormat->Stream[ 0 ].SampleRate = \1.nSamplesPerSec;\n"
         r"        }\n"
         r"        else if( \1.wBitsPerSample == WAVEBANKMINIFORMAT_BITDEPTH_8 )\n        {\n"
         r"            pFormat->SampleType = XAUDIOSAMPLETYPE_8BITPCM;\n"
         r"            pFormat->SampleRate = \1.nSamplesPerSec;\n"
         r"            pFormat->ChannelCount = \1.nChannels;\n"
         r"        }\n"
         r"        else if( \1.wBitsPerSample == WAVEBANKMINIFORMAT_BITDEPTH_16 )\n        {\n"
         r"            pFormat->SampleType = XAUDIOSAMPLETYPE_16BITPCM;\n"
         r"            pFormat->SampleRate = \1.nSamplesPerSec;\n"
         r"            pFormat->ChannelCount = \1.nChannels;\n"
         r"        }\n"
         r"        else\n            return S_FALSE;\n", 2),
        (r"PlayRegion\.dwLength;(\n\n    return S_OK;)", r"Duration;\1", 1),
        # CreateStream: Open has already made the voice
        (r"    for\( int i = 0; i < MAX_STREAMVOICE; \+\+i \)\n    \{\n        // if the class is not init.*?\n    \}\n",
         "    m_dwNumStreamVoice ++;\n    *pStreamVoice = &m_StreamVoice[ 0 ];\n", 1),
        # Initialize: every channel to its own speaker
        (r"(    SourceVoiceInit\.pContext = this;\n)",
         r"""\1    XAUDIOCHANNELMAPENTRY ChannelMapEntries[ 6 ] =
    {
        { 0, 0, 1.0f }, { 1, 1, 1.0f }, { 2, 2, 1.0f },
        { 3, 3, 1.0f }, { 4, 4, 1.0f }, { 5, 5, 1.0f },
    };
    XAUDIOCHANNELMAP ChannelMap = { 6, ChannelMapEntries };
    XAUDIOVOICEOUTPUTENTRY OutputEntry = { NULL, &ChannelMap };
    XAUDIOVOICEOUTPUT Output = { 1, &OutputEntry };
    SourceVoiceInit.pVoiceOutput = &Output;
""", 1),
    ],
}
FOLDER = {"PeakMeterEffect": "XactCustomDSPEffects", "CWavebankStream": "XAudioWavebankStream"}


def samples():
    for d in (os.environ.get("PREY360_XDK_SAMPLES"), os.path.join(xdk.XDK, "Source", "Samples"),
              os.path.join(os.path.dirname(xdk.ROOT), "xdk2732", "samples", "XDK", "Source", "Samples")):
        if d and os.path.isdir(os.path.join(d, "Audio")):
            return d
    raise SystemExit("XDK samples not found; set PREY360_XDK_SAMPLES to the XDK's Source/Samples folder")


def generate(name, src):
    text = open(src, encoding="latin1", newline="").read().replace("\r", "")
    for pat, new, count in EDITS[name]:
        text, n = re.subn(pat, new, text, flags=re.S if ".*?" in pat else 0)
        if (count is None and not n) or (count is not None and n != count):
            raise SystemExit("%s: %r matched %d times, expected %s (different XDK?)" % (name, pat[:60], n, count))
    dst = os.path.join(OUT, name)
    if not os.path.exists(dst) or open(dst, encoding="latin1", newline="").read() != text:
        open(dst, "w", encoding="latin1", newline="").write(text)
        print("wrote", os.path.relpath(dst, xdk.ROOT))


if __name__ == "__main__":
    base = samples()
    os.makedirs(OUT, exist_ok=True)
    for name in EDITS:
        generate(name, os.path.join(base, "Audio", FOLDER[name.split(".")[0]], name))
