#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

double __cdecl pow(double x, double y);
double __cdecl exp(double x);
double __cdecl tanh(double x);
double __cdecl fabs(double x);

typedef intptr_t VstIntPtr;
typedef int32_t VstInt32;

struct AEffect;
typedef VstIntPtr (*audioMasterCallback)(struct AEffect *effect, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt);
typedef VstIntPtr (*AEffectDispatcherProc)(struct AEffect *effect, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt);
typedef void (*AEffectProcessProc)(struct AEffect *effect, float **inputs, float **outputs, VstInt32 sampleFrames);
typedef void (*AEffectProcessDoubleProc)(struct AEffect *effect, double **inputs, double **outputs, VstInt32 sampleFrames);
typedef void (*AEffectSetParameterProc)(struct AEffect *effect, VstInt32 index, float parameter);
typedef float (*AEffectGetParameterProc)(struct AEffect *effect, VstInt32 index);

typedef struct AEffect {
  VstInt32 magic;
  AEffectDispatcherProc dispatcher;
  AEffectProcessProc process;
  AEffectSetParameterProc setParameter;
  AEffectGetParameterProc getParameter;
  VstInt32 numPrograms;
  VstInt32 numParams;
  VstInt32 numInputs;
  VstInt32 numOutputs;
  VstInt32 flags;
  VstIntPtr resvd1;
  VstIntPtr resvd2;
  VstInt32 initialDelay;
  VstInt32 realQualities;
  VstInt32 offQualities;
  float ioRatio;
  void *object;
  void *user;
  VstInt32 uniqueID;
  VstInt32 version;
  AEffectProcessProc processReplacing;
  AEffectProcessDoubleProc processDoubleReplacing;
  char future[56];
} AEffect;

enum {
  kEffectMagic = 0x56737450,
  kEffFlagsCanReplacing = 1 << 4,
  kEffOpen = 0,
  kEffClose = 1,
  kEffSetProgram = 2,
  kEffGetProgram = 3,
  kEffSetProgramName = 4,
  kEffGetProgramName = 5,
  kEffGetParamLabel = 6,
  kEffGetParamDisplay = 7,
  kEffGetParamName = 8,
  kEffSetSampleRate = 10,
  kEffSetBlockSize = 11,
  kEffMainsChanged = 12,
  kEffGetEffectName = 45,
  kEffGetVendorString = 47,
  kEffGetProductString = 48,
  kEffGetVendorVersion = 49,
  kEffCanDo = 51
};

enum {
  kParamThreshold = 0,
  kParamProtection = 1,
  kParamRelease = 2,
  kParamOutput = 3,
  kNumParams = 4
};

typedef struct PluginState {
  audioMasterCallback host;
  float sampleRate;
  float params[kNumParams];
  float gain;
  char programName[32];
} PluginState;

static float clampf(float x, float lo, float hi) {
  if (x < lo) return lo;
  if (x > hi) return hi;
  return x;
}

static float db_to_amp(float db) {
  return (float)pow(10.0, (double)db / 20.0);
}

static float param_to_threshold_db(float p) {
  return -36.0f + clampf(p, 0.0f, 1.0f) * 36.0f;
}

static float param_to_release_ms(float p) {
  return 18.0f + clampf(p, 0.0f, 1.0f) * 180.0f;
}

static float param_to_output_db(float p) {
  return -6.0f + clampf(p, 0.0f, 1.0f) * 12.0f;
}

static PluginState *state_from_effect(AEffect *effect) {
  return (PluginState *)effect->object;
}

static void copy_text(void *ptr, const char *text, size_t maxLen) {
  if (!ptr) return;
  strncpy((char *)ptr, text, maxLen - 1);
  ((char *)ptr)[maxLen - 1] = '\0';
}

static void format_float(void *ptr, float value, int decimals) {
  if (!ptr) return;
  char fmt[12];
  wsprintfA(fmt, "%%.%df", decimals);
  wsprintfA((char *)ptr, fmt, value);
}

static void set_parameter(AEffect *effect, VstInt32 index, float parameter) {
  PluginState *state = state_from_effect(effect);
  if (!state || index < 0 || index >= kNumParams) return;
  state->params[index] = clampf(parameter, 0.0f, 1.0f);
}

static float get_parameter(AEffect *effect, VstInt32 index) {
  PluginState *state = state_from_effect(effect);
  if (!state || index < 0 || index >= kNumParams) return 0.0f;
  return state->params[index];
}

static void process_replacing(AEffect *effect, float **inputs, float **outputs, VstInt32 sampleFrames) {
  PluginState *state = state_from_effect(effect);
  if (!state || !inputs || !outputs) return;

  const float thresholdDb = param_to_threshold_db(state->params[kParamThreshold]);
  const float threshold = db_to_amp(thresholdDb);
  const float protection = 0.55f + state->params[kParamProtection] * 0.43f;
  const float releaseMs = param_to_release_ms(state->params[kParamRelease]);
  const float output = db_to_amp(param_to_output_db(state->params[kParamOutput]));
  const float releaseCoeff = (float)exp(-1.0 / (0.001 * releaseMs * state->sampleRate));
  float gain = state->gain;

  for (VstInt32 i = 0; i < sampleFrames; ++i) {
    float left = inputs[0] ? inputs[0][i] : 0.0f;
    float right = inputs[1] ? inputs[1][i] : left;
    const float absLeft = (float)fabs((double)left);
    const float absRight = (float)fabs((double)right);
    const float peak = absLeft > absRight ? absLeft : absRight;
    float targetGain = 1.0f;

    if (peak > threshold && peak > 0.000001f) {
      const float over = peak / threshold;
      const float compressedPeak = threshold * (float)pow((double)over, (double)(1.0f - protection));
      targetGain = clampf(compressedPeak / peak, 0.05f, 1.0f);
    }

    if (targetGain < gain) {
      gain = targetGain;
    } else {
      gain = targetGain + releaseCoeff * (gain - targetGain);
    }

    left *= gain * output;
    right *= gain * output;

    outputs[0][i] = (float)tanh((double)(left * 1.08f)) / 1.08f;
    outputs[1][i] = (float)tanh((double)(right * 1.08f)) / 1.08f;
  }

  state->gain = clampf(gain, 0.05f, 1.0f);
}

static VstIntPtr dispatcher(AEffect *effect, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt) {
  PluginState *state = state_from_effect(effect);
  switch (opcode) {
    case kEffOpen:
      return 1;
    case kEffClose:
      if (state) free(state);
      if (effect) free(effect);
      return 1;
    case kEffSetProgram:
      return 1;
    case kEffGetProgram:
      return 0;
    case kEffSetProgramName:
      if (state && ptr) copy_text(state->programName, (const char *)ptr, sizeof(state->programName));
      return 1;
    case kEffGetProgramName:
      copy_text(ptr, state ? state->programName : "FPS Guard", 24);
      return 1;
    case kEffGetParamName:
      if (index == kParamThreshold) copy_text(ptr, "Threshold", 24);
      else if (index == kParamProtection) copy_text(ptr, "Protection", 24);
      else if (index == kParamRelease) copy_text(ptr, "Release", 24);
      else if (index == kParamOutput) copy_text(ptr, "Output", 24);
      return 1;
    case kEffGetParamDisplay:
      if (!state) return 0;
      if (index == kParamThreshold) format_float(ptr, param_to_threshold_db(state->params[index]), 1);
      else if (index == kParamProtection) format_float(ptr, 55.0f + state->params[index] * 43.0f, 0);
      else if (index == kParamRelease) format_float(ptr, param_to_release_ms(state->params[index]), 0);
      else if (index == kParamOutput) format_float(ptr, param_to_output_db(state->params[index]), 1);
      return 1;
    case kEffGetParamLabel:
      if (index == kParamThreshold || index == kParamOutput) copy_text(ptr, "dB", 8);
      else if (index == kParamProtection) copy_text(ptr, "%", 8);
      else if (index == kParamRelease) copy_text(ptr, "ms", 8);
      return 1;
    case kEffSetSampleRate:
      if (state && opt > 1000.0f) state->sampleRate = opt;
      return 1;
    case kEffSetBlockSize:
      return 1;
    case kEffMainsChanged:
      if (state && value) state->gain = 1.0f;
      return 1;
    case kEffGetEffectName:
      copy_text(ptr, "FPSGuard Peak", 32);
      return 1;
    case kEffGetVendorString:
      copy_text(ptr, "Local FPSGuard", 64);
      return 1;
    case kEffGetProductString:
      copy_text(ptr, "FPSGuard Peak Protector", 64);
      return 1;
    case kEffGetVendorVersion:
      return 1000;
    case kEffCanDo:
      if (ptr && strcmp((const char *)ptr, "receiveVstEvents") == 0) return 0;
      if (ptr && strcmp((const char *)ptr, "receiveVstMidiEvent") == 0) return 0;
      return -1;
    default:
      return 0;
  }
}

__declspec(dllexport) AEffect *VSTPluginMain(audioMasterCallback audioMaster) {
  AEffect *effect = (AEffect *)calloc(1, sizeof(AEffect));
  PluginState *state = (PluginState *)calloc(1, sizeof(PluginState));
  if (!effect || !state) return NULL;

  state->host = audioMaster;
  state->sampleRate = 48000.0f;
  state->gain = 1.0f;
  state->params[kParamThreshold] = 0.72f;  // -10.1 dB
  state->params[kParamProtection] = 0.70f;
  state->params[kParamRelease] = 0.18f;    // about 50 ms
  state->params[kParamOutput] = 0.50f;     // 0 dB
  copy_text(state->programName, "FPS Guard", sizeof(state->programName));

  effect->magic = kEffectMagic;
  effect->dispatcher = dispatcher;
  effect->processReplacing = process_replacing;
  effect->setParameter = set_parameter;
  effect->getParameter = get_parameter;
  effect->numPrograms = 1;
  effect->numParams = kNumParams;
  effect->numInputs = 2;
  effect->numOutputs = 2;
  effect->flags = kEffFlagsCanReplacing;
  effect->object = state;
  effect->uniqueID = 0x46504731; // FPG1
  effect->version = 1000;
  effect->initialDelay = 0;
  return effect;
}

__declspec(dllexport) AEffect *main(audioMasterCallback audioMaster) {
  return VSTPluginMain(audioMaster);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
  (void)instance;
  (void)reason;
  (void)reserved;
  return TRUE;
}
