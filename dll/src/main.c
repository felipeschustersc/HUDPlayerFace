// PlayerFace.dll - the player's own character, rendered live in 3D in a diamond portrait on the HUD.
//
// Loaded by l2.exe through its import table (tools/add_import.py <l2.exe>). Settings: system/PlayerFace.ini,
// read again every second while the game runs.
//
// How the engine draws one actor on its own (taken from UCanvas::DrawActor and UCanvas::execDrawPortal):
//   RI->PushState(), RI->SetViewport(x, y, w, h), RI->Clear(depth), FActorSceneNode(Viewport,
//   &Viewport->RenderTarget, Actor, ViewActor, CamLocation, CamRotation, FOV), node->Render(RI), RI->PopState().
// FActorSceneNode is an FCameraSceneNode that renders only its actor (+0x1f4) with its lights, through
// FDynamicActor::Render.
//
// Aspect: FCameraSceneNode::UpdateMatrices (run by the constructor) builds the projection from
// RenderTarget->GetWidth() / GetHeight() (vtable +0x28 / +0x2c), the whole screen. While the node is
// constructed, the render target gets a copy of its vtable whose two entries return the size of the box,
// so that the projection and every matrix derived from it match the box.
//
// Names: FDynamicActor::Render also draws the name, title, HP bar and chat of the actor (UCanvas::DrawTargetName
// and the others hooked below), projected with the camera of the node. Those calls are skipped while the
// portrait is rendered.
//
// Face: APawn::GetHeadBoneName returns the FName at pawn +0x450. The mesh (+0x104, a USkeletalMesh) gives its
// instance with UMesh::MeshGetInstance(Actor) (vtable +0x98). USubSkeletalMeshInstance::MatchRefBone(FName) gives the
// bone index (aliases included), and GetBonePosition(DWORD index, FVector&) (vtable +0x150) its position in world
// space. The FName version (+0x154) is not used: it returns 0 unless the bone is the last one (its bounds check
// is reversed). The camera looks at that point.
//
// Idle pose: the portrait does not play the live animation (walking, attacking). While the character stands
// still for a second in an idle animation (PoseMatch / PoseExclude in the ini), its base animation channel is
// copied. For the portrait it is put in place of the live channels (frame moved on by the time since the copy;
// the other channels, blended animations, are left out with the channel count), the cached pose is
// invalidated, the node is rendered, and the live channels are put back, the cache invalidated again. The channels are written directly: USkeletalMeshInstance::SetAnimSequence also calls
// APawn::UpdateMeshSound, which plays the sounds of the animation. GetFrame is hooked: in the portrait, each
// instance it runs for gets the idle channels too, and the pawn's cache is cleared before each call. The head
// bone is read in the idle pose right after the render and kept relative to the pawn, so the camera does not
// follow the walking either.
//
// Fixed posture: bone controllers move bones on top of the animation. APawn::FaceRotation turns the head to the
// target with SetBoneDirection (instance +0x1a8, count +0x1ac); foot placement and scripts use SetBoneRotation /
// SetBoneLocation (+0x19c, count +0x1a0). While the portrait renders, those counts are 0 (HeadForward,
// FixedPosture). The damage reaction is APawn::SpineRotation: while bit 0 of pawn +0x73c is set, it bends the
// spine bone of the computed pose; that bit is cleared while the portrait renders.
//
// Skinning: the pose computed by GetFrame (FCoords per bone at +0xc4) is not enough, the vertices are skinned
// from it only when USubSkeletalMeshInstance::DrawSection asks for it.
// - CPU skinning (this client: GL2GPUSkinning and GL2Shader are 0): DrawSection takes the skin stream's entry of
//   the vertex pool (Engine.dll RVA 0x376d50, cdecl (stream, update)). With update set, the entry's revision goes
//   up and the device skins the vertices again; DrawSection sets it only once per frame of the actor, so in the
//   portrait the vertices of the world render (the live animation) were drawn. The hook forces update there.
// - GPU skinning (not used by this client, untested): DrawSection keeps the bone matrices (TArray of FCoords at
//   +0xd0, count +0xd4) while APawn::IsSameAnim() is true. The DrawSection hook sets that count to 0 before and
//   after each call in the portrait, so they are built from the idle pose there and from the live one next frame.
//
// Skin: instead of the drawn background, frame and level plate, images are used, as the Garden status window
// does: SkinImage (background and frame of the diamond), LevelImage (under the level) and DigitsImage (the digits
// 0-9 side by side). The Garden images (skin folder) are built into the DLL with #embed and used when the ini
// names no file; a file in the system folder (PNG / BMP, read with GDI+) replaces one, "none" leaves it out.
// Their layout is given in pixels of SkinImage; the image is scaled so that its diamond fills the box.
//
// Level: UNetworkHandler::GetUser(id) (it does not use this) gives the User of the pawn's id (pawn +0x60, as
// nwindow's GetPlayerInfo does); the level is User +0x58 (copied to UserInfo.nLevel by
// UUIScript::User2FUserInfo). It is written with a Windows font (GDI, antialiased) on a plate texture made
// here, centered on the bottom of the box.
//
// Mouse: the game window (the largest window of the render thread) is subclassed. A left button press on the box
// or the level plate is not passed to the game. Released where it was pressed, it targets the player, as a
// click on the status window does: UIScript RequestSelfTarget calls an nwindow.dll function (RVA 0x14c600,
// this = the pointer at RVA 0x3663bc) that sends the action on the player's own id, Shift included. Moved more
// than a few pixels first, it drags the box; the new position goes to the ini on release.
//
// The game also reads the mouse buttons through DirectInput: UWindowsViewport::CauseInputEvent (WinDrv.dll), where
// every input event goes, is hooked too, and a left button press with the cursor on the box is swallowed with
// its release.
//
// Light: in the portrait the lights of the place (FActorSceneNode::Render gathers them from the actor's leaves)
// would change while the character walks. FDynamicActor::Render is hooked: in the portrait its light list is
// one directional light made here (as the editor's mesh viewer does), from the camera side; the ambient color
// goes through FRenderInterface::SetAmbientLight (vtable +0x20), swapped for the portrait's.
//
// Where: UInteractionMaster::MasterProcessPostRender(UCanvas*) is called by FPlayerSceneNode::Render after
// the world, and draws the interactions, the game interface (nwindow) among them. The portrait is drawn just
// before it: over the world, under the windows.
//
// Background and frame: textures made here (as in RankIcons.dll: StaticConstructObject(UTexture), Format RGBA8
// at +0x578, UTexture::Init, pixels in mip 0, ParseParms, AddToRoot) drawn with UCanvas::DrawTexture, the
// background before the actor and the frame after it. Their size is a power of two, the box in the top-left
// corner, drawn texel for pixel. Shape=1 is a diamond: the actor is clipped to it with the depth buffer. The box
// is cleared to depth 0 (nothing passes the depth test), then each row inside the diamond to depth 1, one
// SetViewport + Clear per row; outside, the world stays visible.
//
// Offsets: UCanvas +0xa4 Viewport, +0xa8 FCanvasUtil*. UViewport +0x3c Actor (player controller),
// +0xdc RenderTarget, +0x154 RenderInterface. Controller +0x3bc Pawn, +0x3c8 FOVAngle.
// AActor +0x104 Mesh, +0x1bc Location (FVector), +0x1c8 Rotation (FRotator: pitch, yaw, roll, 65536 = 360
// degrees). APawn +0x450 head bone name.
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "MinHook.h"

#define THISCALL __attribute__((thiscall))

#define CANVAS_VIEWPORT 0xa4
#define CANVAS_UTIL     0xa8
#define VP_ACTOR        0x3c
#define VP_RENDERTARGET 0xdc
#define VP_RI           0x154
#define PC_PAWN         0x3bc
#define PC_FOVANGLE     0x3c8
#define ACTOR_MESH      0x104
#define ACTOR_LOCATION  0x1bc
#define ACTOR_ROTATION  0x1c8
#define PAWN_HEADBONE   0x450
#define PAWN_USERID     0x60
#define USER_LEVEL      0x58

#define RI_PUSHSTATE    (0x00 / 4)
#define RI_POPSTATE     (0x04 / 4)
#define RI_SETVIEWPORT  (0x0c / 4)
#define RI_CLEAR        (0x10 / 4)
#define RT_GETWIDTH     (0x28 / 4)
#define RT_GETHEIGHT    (0x2c / 4)
#define NODE_RENDER     (0x08 / 4)
#define MESH_GETINST    (0x98 / 4)
#define INST_BONEPOS    (0x150 / 4)   // GetBonePosition(DWORD index, FVector&)
#define CANVAS_DRAWTEX  (0xa0 / 4)
#define RT_VTABLE_SLOTS 48

// Animation of a USkeletalMeshInstance: channels (TArray of 0x70 bytes) at +0x184 / count +0x188; in a channel
// +0x08 sequence (FName), +0x10 frame (0..1), +0x20 rate (frames per second / frame count), +0x4c blend alpha.
// GetFrame keeps the pose computed for (GTicks at +0x6c, channel 0 frame at +0x74): clearing +0x6c makes it
// compute the pose again.
#define INST_STAMP    0x6c
#define INST_CHANNELS 0x184
#define INST_NUMCHAN  0x188
#define CHAN_SIZE     0x70
#define INST_BONEMATS_NUM 0xd4       // count of the bone matrices kept by DrawSection
#define INST_NUMDIRS    0x1ac        // TArray of bone directions (SetBoneDirection: head look, waist twist): count
#define INST_NUMROTS    0x1a0        // TArray of bone rotations / locations (SetBoneRotation, SetBoneLocation): count
#define PAWN_DAMAGEACT  0x73c        // bit 0: damage reaction running (APawn::IsDamageAct, cleared by SpineRotation)
#define CHAN_SEQ      0x08
#define CHAN_FRAME    0x10
#define CHAN_RATE     0x20
#define MAX_CHAN      16

#define TEX_FORMAT 0x578
#define TEX_MIPS   0x5f0
#define MIP_DATA   0x1c
#define MIP_SIZE   0x20
#define TEXF_RGBA8 5

typedef struct { float x, y, z; } Vec;

typedef void  (THISCALL *PostRenderFn)(void* master, void* canvas);
typedef void* (THISCALL *ActorNodeFn)(void* node, void* viewport, void* rt, void* actor, void* viewActor,
                                      float x, float y, float z, int pitch, int yaw, int roll, float fov);
typedef void  (THISCALL *VoidFn)(void* obj);
typedef void  (THISCALL *PtrFn)(void* obj, void* arg);
typedef void  (THISCALL *SetViewportFn)(void* ri, int x, int y, int w, int h);
typedef void  (THISCALL *ClearFn)(void* ri, int useColor, uint32_t color, int useDepth, float depth,
                                  int useStencil, uint32_t stencil);
typedef int   (THISCALL *SizeFn)(void* rt);
typedef void* (THISCALL *GetInstFn)(void* mesh, void* actor);
typedef int   (THISCALL *BonePosFn)(void* inst, int index, Vec* out);
typedef int   (THISCALL *MatchBoneFn)(void* inst, int name);
typedef int   (THISCALL *IsAFn)(void* obj, void* cls);
typedef void  (THISCALL *DrawTextureFn)(void* canvas, int x, int y, int w, int h, float u, float v, float ul,
                                        float vl, void* tex, uint32_t alpha, uint32_t flag);
typedef void* (__cdecl *StaticClassFn)(void);
typedef void* (__cdecl *TransientFn)(void);
typedef void* (__cdecl *ConstructFn)(void* cls, void* outer, int name, uint32_t flags, void* tmpl, void* err,
                                     void* subRoot);
typedef void  (THISCALL *TexInitFn)(void* tex, int w, int h);
typedef void* (THISCALL *NameInitFn)(int* name, const wchar_t* text, int findType);   // FNAME_Find = 0
typedef const wchar_t* (THISCALL *NameStrFn)(const int* name);
typedef void  (THISCALL *ParseParmsFn)(void* obj, const wchar_t* parms);

// Name drawing of the actor, skipped while the portrait is rendered. Arguments as 32-bit words.
typedef void (THISCALL *Args5Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void (THISCALL *Args9Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                 uint32_t, uint32_t);
typedef void (THISCALL *Args10Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t, uint32_t);
typedef void (THISCALL *Args12Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

static PostRenderFn pOrigPostRender;
static ActorNodeFn pNodeInit;
static VoidFn pNodeFree, pUtilFlush, pAddToRoot, pRemoveFromRoot;
static IsAFn pIsA;
typedef void* (THISCALL *GetUserFn)(void* handler, int id);
static GetUserFn pGetUser;
static void* pSkelMeshClass;
static StaticClassFn pTexClass;
static TransientFn pTransient;
static ConstructFn pConstruct;
static TexInitFn pTexInit;
static ParseParmsFn pParseParms;
static void** pGError;
static NameInitFn pNameInit;
static MatchBoneFn pMatchBone;
static NameStrFn pNameStr;
static Args10Fn pOrigTargetName, pOrigDepthBar;
static Args9Fn pOrigOptionName;
static Args12Fn pOrigCoordText;
static Args5Fn pOrigChat;
typedef void (THISCALL *Args6Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static Args6Fn pOrigGetFrame;
typedef void (THISCALL *Args11Fn)(void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t, uint32_t, uint32_t);
static Args11Fn pOrigDrawSection;
typedef void (THISCALL *ActorRenderFn)(void* dynActor, void* node, void* lights, void* projectors, void* ri);
static ActorRenderFn pOrigActorRender;
typedef int (THISCALL *CauseInputFn)(void* viewport, int key, int action, float delta);
static CauseInputFn pOrigCauseInput;
static void HookInput(void);
typedef void* (__cdecl *SkinPoolFn)(void* stream, int update);
static SkinPoolFn pOrigSkinPool;
#define SKINPOOL_RVA 0x376d50        // Engine.dll: vertex pool entry of a skin stream (stream, update), cdecl

static char g_dir[MAX_PATH], g_ini[MAX_PATH];
static CRITICAL_SECTION g_logLock;
static DWORD g_lastIni;
static int g_busy;                   // inside DrawPortrait
static int g_rendering;              // inside the node's Render: the actor's name is not drawn

// Render thread only.
static __attribute__((aligned(16))) uint8_t g_node[0x800];   // FActorSceneNode is 0x1f8 bytes
static void* g_rtVtable[RT_VTABLE_SLOTS];
static int g_boxW, g_boxH;
static void* g_bgTex;                // background and frame textures, for the settings in g_texKey
static void* g_frameTex;
static struct { int size, shape, frameWidth; uint32_t background, frameColor, frameShade, frameOutline; } g_texKey;
static int g_boneName;               // FName of HeadBoneName (ini), looked up once
static char g_boneNameText[64];

// Idle pose: the base animation channel (0) copied while the character stood still in an idle animation,
// played in the portrait instead of the live ones. The other channels (damage reaction and other blended
// animations) are left out of the portrait: the channel count is set to the idle one while it renders.
static struct
{
    int valid, count, seq;
    DWORD time;                      // when copied: the frame goes on from there
    char name[64];
    uint8_t data[MAX_CHAN * CHAN_SIZE];
} g_idle;
#define MAX_POSED 24
static struct { void* inst; int count; uint8_t data[MAX_CHAN * CHAN_SIZE]; } g_posed[MAX_POSED];
static int g_posedCount;             // instances in the idle pose during the portrait, live channels saved
static int g_posing;                 // the GetFrame hook poses the instances it sees
static void* g_poseMain;             // the pawn's own instance
static float g_poseFrame;
static float g_lastLoc[3];
static int g_lastSeq;
static char g_seqName[64];
static DWORD g_stillSince;
static Vec g_headLocal;              // head bone in the idle pose, relative to the pawn (location, yaw)
static int g_headLocalOk;

static struct
{
    int enabled, log;
    int posX, posY, size;            // box on screen; a negative position counts from the right / bottom
    float fov;                       // degrees
    float distance;                  // camera distance in front of the face
    int headBone;                    // 1 = aim at the head bone, 0 = at the pawn location + HeadZ
    int headForward;                 // 1 = no bone directions in the portrait: the head does not turn to the target
    int fixedPosture;                // 1 = no damage reaction nor bone rotations / locations in the portrait
    char boneName[64];               // bone tried when the pawn's own head bone is not found
    float faceZ;                     // height of the aimed point above the head bone
    float headZ;                     // without the bone: height of the face above the pawn location
    float camZ;                      // camera height relative to the aimed point
    float sideOffset;                // camera to the side (> 0 = the character's left), for a 3/4 view
    float pitch, yawOffset;          // degrees
    uint32_t background;             // 0xAARRGGBB
    int shape;                       // 0 = square, 1 = diamond
    int frameWidth;                  // pixels, 0 = no frame
    uint32_t frameColor, frameShade, frameOutline;   // frame: outer color, inner color, outline (0xAARRGGBB)
    int showLevel;
    char levelFormat[32], levelFont[64];
    int levelFontSize, levelOffsetY;
    uint32_t levelColor;
    int draggable;                   // 1 = the box can be moved with the mouse
    char skinImage[MAX_PATH], levelImage[MAX_PATH], digitsImage[MAX_PATH];   // system folder files; empty = built-in
    float skinX, skinY, skinRadius, skinBorder;   // diamond of SkinImage: center, half diagonal, border (pixels)
    float levelImageX, levelImageY;  // LevelImage's top-left corner, in SkinImage pixels
    float digitsX, digitsY;          // digits: center x and top y, in SkinImage pixels
    int digitW, digitH, digitAdvance;   // in DigitsImage: size of a digit; distance between two digits
    float digitScale;                // size of the digits (1 = scaled as SkinImage), around their center
    int portraitLight;               // 1 = fixed light in the portrait, 0 = the lights of the place
    uint32_t ambient, lightColor;
    float lightBrightness, lightYaw, lightPitch;
    int aspectFix, clearZ;
    int pose;                        // 1 = the portrait plays the idle pose, not the live animation
    char poseMatch[128], poseExclude[128];   // idle animation: name contains one of / none of (comma lists)
} cfg;

// ------------------------------------------------------------------ settings, log

static void Log(const char* fmt, ...)
{
    if (!cfg.log) return;
    char path[MAX_PATH], line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    snprintf(path, sizeof(path), "%sPlayerFace.log", g_dir);
    EnterCriticalSection(&g_logLock);
    FILE* f = fopen(path, "a");
    if (f)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fprintf(f, "%02d:%02d:%02d.%03d %s\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, line);
        fclose(f);
    }
    LeaveCriticalSection(&g_logLock);
}

static int IniInt(const char* key, int def)
{
    char buf[32];
    GetPrivateProfileStringA("PlayerFace", key, "", buf, sizeof(buf), g_ini);
    if (!buf[0]) return def;
    return (int)strtoul(buf, NULL, 0);
}

static float IniFloat(const char* key, float def)
{
    char buf[32];
    GetPrivateProfileStringA("PlayerFace", key, "", buf, sizeof(buf), g_ini);
    if (!buf[0]) return def;
    return (float)strtod(buf, NULL);
}

static void LoadConfig(void)
{
    cfg.enabled    = IniInt("Enabled", 1);
    cfg.log        = IniInt("Log", 0);
    cfg.posX       = IniInt("PosX", 8);
    cfg.posY       = IniInt("PosY", 96);
    cfg.size       = IniInt("Size", 96);
    cfg.fov        = IniFloat("FOV", 24.0f);
    cfg.distance   = IniFloat("Distance", 30.0f);
    cfg.headBone   = IniInt("HeadBone", 1);
    cfg.headForward = IniInt("HeadForward", 1);
    cfg.fixedPosture = IniInt("FixedPosture", 1);
    GetPrivateProfileStringA("PlayerFace", "HeadBoneName", "Bip01 Head", cfg.boneName, sizeof(cfg.boneName), g_ini);
    cfg.faceZ      = IniFloat("FaceZ", 1.0f);
    cfg.headZ      = IniFloat("HeadZ", 19.0f);
    cfg.camZ       = IniFloat("CamZ", 0.0f);
    cfg.sideOffset = IniFloat("SideOffset", 0.0f);
    cfg.pitch      = IniFloat("Pitch", 0.0f);
    cfg.yawOffset  = IniFloat("YawOffset", 0.0f);
    cfg.background = (uint32_t)IniInt("Background", (int)0xFF101418);
    cfg.shape      = IniInt("Shape", 1);
    cfg.frameWidth = IniInt("FrameWidth", 4);
    cfg.frameColor = (uint32_t)IniInt("FrameColor", (int)0xFFD8B060);
    cfg.frameShade = (uint32_t)IniInt("FrameShade", (int)0xFF7A5424);
    cfg.frameOutline = (uint32_t)IniInt("FrameOutline", (int)0xFF140E08);
    cfg.showLevel  = IniInt("ShowLevel", 1);
    GetPrivateProfileStringA("PlayerFace", "LevelFormat", "%d", cfg.levelFormat, sizeof(cfg.levelFormat), g_ini);
    GetPrivateProfileStringA("PlayerFace", "LevelFont", "Tahoma", cfg.levelFont, sizeof(cfg.levelFont), g_ini);
    cfg.levelFontSize = IniInt("LevelFontSize", 13);
    cfg.levelColor = (uint32_t)IniInt("LevelColor", (int)0xFFF4E2A8);
    cfg.levelOffsetY = IniInt("LevelOffsetY", 0);
    cfg.draggable  = IniInt("Draggable", 1);
    GetPrivateProfileStringA("PlayerFace", "SkinImage", "", cfg.skinImage, sizeof(cfg.skinImage), g_ini);
    GetPrivateProfileStringA("PlayerFace", "LevelImage", "", cfg.levelImage, sizeof(cfg.levelImage), g_ini);
    GetPrivateProfileStringA("PlayerFace", "DigitsImage", "", cfg.digitsImage, sizeof(cfg.digitsImage), g_ini);
    cfg.skinX      = IniFloat("SkinX", 43.0f);
    cfg.skinY      = IniFloat("SkinY", 43.0f);
    cfg.skinRadius = IniFloat("SkinRadius", 40.0f);
    cfg.skinBorder = IniFloat("SkinBorder", 4.0f);
    cfg.levelImageX = IniFloat("LevelImageX", 4.0f);
    cfg.levelImageY = IniFloat("LevelImageY", 47.0f);
    cfg.digitsX    = IniFloat("DigitsX", 43.5f);
    cfg.digitsY    = IniFloat("DigitsY", 70.0f);
    cfg.digitW     = IniInt("DigitWidth", 12);
    cfg.digitH     = IniInt("DigitHeight", 16);
    cfg.digitAdvance = IniInt("DigitAdvance", 10);
    cfg.digitScale = IniFloat("DigitScale", 0.85f);
    if (cfg.digitScale < 0.1f) cfg.digitScale = 0.1f;
    if (cfg.skinRadius < 1.0f) cfg.skinRadius = 1.0f;
    cfg.portraitLight = IniInt("PortraitLight", 1);
    cfg.ambient    = (uint32_t)IniInt("Ambient", (int)0xFF5A5A5A);
    cfg.lightColor = (uint32_t)IniInt("LightColor", (int)0xFFFFF4E0);
    cfg.lightBrightness = IniFloat("LightBrightness", 1.0f);
    cfg.lightYaw   = IniFloat("LightYaw", 30.0f);
    cfg.lightPitch = IniFloat("LightPitch", 35.0f);
    cfg.aspectFix  = IniInt("AspectFix", 1);
    cfg.clearZ     = IniInt("ClearZ", 1);
    cfg.pose       = IniInt("Pose", 1);
    GetPrivateProfileStringA("PlayerFace", "PoseMatch", "wait", cfg.poseMatch, sizeof(cfg.poseMatch), g_ini);
    GetPrivateProfileStringA("PlayerFace", "PoseExclude", "sit,atk", cfg.poseExclude, sizeof(cfg.poseExclude), g_ini);
    if (cfg.size < 16) cfg.size = 16;
    if (cfg.size > 1024) cfg.size = 1024;
    if (cfg.fov < 2.0f) cfg.fov = 2.0f;
    if (cfg.fov > 120.0f) cfg.fov = 120.0f;
    if (cfg.shape != 1) cfg.shape = 0;
    if (cfg.frameWidth < 0) cfg.frameWidth = 0;
    if (cfg.frameWidth > cfg.size / 4) cfg.frameWidth = cfg.size / 4;
    if (cfg.levelFontSize < 6) cfg.levelFontSize = 6;
    if (cfg.levelFontSize > 64) cfg.levelFontSize = 64;
    // Only one number may be printed: anything else in the format is dropped.
    const char* pct = strchr(cfg.levelFormat, '%');
    if (!pct || pct[1] != 'd' || strchr(pct + 2, '%')) strcpy(cfg.levelFormat, "%d");
}

static int Readable(const void* p, size_t n)
{
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || !VirtualQuery(p, &mbi, sizeof(mbi))) return 0;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    return (const uint8_t*)p + n <= (const uint8_t*)mbi.BaseAddress + mbi.RegionSize;
}

// ------------------------------------------------------------------ background and frame

// Distance of the center of pixel (i, j) from the edge of an s x s box, in pixels (> 0 inside).
static float EdgeDist(int s, int i, int j)
{
    float h = s * 0.5f, px = i + 0.5f, py = j + 0.5f;
    if (cfg.shape == 1) return (h - fabsf(px - h) - fabsf(py - h)) * 0.70710678f;
    float d = px;
    if (py < d) d = py;
    if (s - px < d) d = s - px;
    if (s - py < d) d = s - py;
    return d;
}

// Part of a pixel covered at distance d from an edge (antialiasing).
static float Cover(float d)
{
    return d <= -0.5f ? 0.0f : d >= 0.5f ? 1.0f : d + 0.5f;
}

static uint32_t Mix(uint32_t a, uint32_t b, float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    uint32_t out = 0;
    for (int sh = 0; sh < 32; sh += 8)
    {
        float ca = (float)((a >> sh) & 0xff), cb = (float)((b >> sh) & 0xff);
        out |= (uint32_t)(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

static uint32_t Fade(uint32_t argb, float cover)
{
    uint32_t a = (uint32_t)((float)(argb >> 24) * cover + 0.5f);
    return a << 24 | (argb & 0xffffff);
}

// Texture of the box (s x s pixels in the top-left corner of a power of two): the background, or the frame.
// The pixels are 0xAARRGGBB, B, G, R, A in memory, as the icons of RankIcons.dll.
static void* BoxTexture(int s, int frame)
{
    int t = 16;
    while (t < s) t <<= 1;
    void* tex = pConstruct(pTexClass(), pTransient(), 0, 0, NULL, pGError ? *pGError : NULL, NULL);
    if (!tex) { Log("StaticConstructObject(UTexture) failed"); return NULL; }
    *((uint8_t*)tex + TEX_FORMAT) = TEXF_RGBA8;
    pTexInit(tex, t, t);
    uint8_t* mips = *(uint8_t**)((uint8_t*)tex + TEX_MIPS);
    int count = *(int*)((uint8_t*)tex + TEX_MIPS + 4);
    if (count <= 0 || !Readable(mips, MIP_SIZE + 4)) { Log("texture without mip"); return NULL; }
    uint32_t* px = *(uint32_t**)(mips + MIP_DATA);
    int size = *(int*)(mips + MIP_SIZE);
    if (size != t * t * 4 || !Readable(px, size)) { Log("unexpected mip (%d bytes)", size); return NULL; }
    memset(px, 0, (size_t)size);
    float w = (float)cfg.frameWidth;
    for (int j = 0; j < s; j++)
        for (int i = 0; i < s; i++)
        {
            float d = EdgeDist(s, i, j);
            if (!frame) { px[j * t + i] = Fade(cfg.background, Cover(d)); continue; }
            float cover = Cover(d) - Cover(d - w);   // the ring between the edge and w pixels inside
            if (cover <= 0.0f) continue;
            uint32_t c = d < 1.0f || w < 2.0f ? cfg.frameOutline
                       : Mix(cfg.frameColor, cfg.frameShade, w > 2.0f ? (d - 1.0f) / (w - 2.0f) : 0.0f);
            px[j * t + i] = Fade(c, cover);
        }
    pParseParms(tex, L"bAlphaTexture=True bMasked=False LODSet=LODSET_Interface");
    pAddToRoot(tex);
    return tex;
}

// Makes the textures again when the settings they depend on change (the ini is read again every second).
static void UpdateTextures(int s)
{
    if (g_texKey.size == s && g_texKey.shape == cfg.shape && g_texKey.frameWidth == cfg.frameWidth
        && g_texKey.background == cfg.background && g_texKey.frameColor == cfg.frameColor
        && g_texKey.frameShade == cfg.frameShade && g_texKey.frameOutline == cfg.frameOutline
        && (g_bgTex || g_frameTex))
        return;
    if (g_bgTex && pRemoveFromRoot) pRemoveFromRoot(g_bgTex);
    if (g_frameTex && pRemoveFromRoot) pRemoveFromRoot(g_frameTex);
    g_bgTex = cfg.background >> 24 ? BoxTexture(s, 0) : NULL;
    g_frameTex = cfg.frameWidth > 0 ? BoxTexture(s, 1) : NULL;
    g_texKey.size = s;
    g_texKey.shape = cfg.shape;
    g_texKey.frameWidth = cfg.frameWidth;
    g_texKey.background = cfg.background;
    g_texKey.frameColor = cfg.frameColor;
    g_texKey.frameShade = cfg.frameShade;
    g_texKey.frameOutline = cfg.frameOutline;
}

static void DrawBox(void* canvas, void* tex, int x, int y, int s)
{
    if (!tex) return;
    DrawTextureFn draw = (DrawTextureFn)(*(void***)canvas)[CANVAS_DRAWTEX];
    draw(canvas, x, y, s, s, 0.0f, 0.0f, (float)s, (float)s, tex, 255, 1);
}

// Depth of the box for the actor: 1 (far) where it may be drawn, 0 (near: the depth test fails) elsewhere.
// Square: one clear. Diamond: 0 everywhere, then 1 row by row inside it, inset (pixels, horizontally) from its
// edge to leave the frame visible.
static void ClipDepth(void* ri, void** riv, int x, int y, int s, float inset)
{
    SetViewportFn viewport = (SetViewportFn)riv[RI_SETVIEWPORT];
    ClearFn clear = (ClearFn)riv[RI_CLEAR];
    if (cfg.shape != 1)
    {
        clear(ri, 0, 0, 1, 1.0f, 0, 0);
        return;
    }
    clear(ri, 0, 0, 1, 0.0f, 0, 0);
    float h = s * 0.5f;
    for (int j = 0; j < s; j++)
    {
        float w = h - fabsf(j + 0.5f - h) - inset;   // half width of the row
        if (w <= 0.0f) continue;
        int x0 = (int)floorf(h - w + 0.5f), x1 = (int)floorf(h + w + 0.5f);
        if (x1 <= x0) continue;
        viewport(ri, x + x0, y + j, x1 - x0, 1);
        clear(ri, 0, 0, 1, 1.0f, 0, 0);
    }
    viewport(ri, x, y, s, s);
}

// ------------------------------------------------------------------ helpers

static int THISCALL BoxWidth(void* rt)  { (void)rt; return g_boxW; }
static int THISCALL BoxHeight(void* rt) { (void)rt; return g_boxH; }

static void NameText(int name, char* out, int size)
{
    const wchar_t* w = pNameStr ? pNameStr(&name) : NULL;
    snprintf(out, size, "#%d", name);
    if (w) WideCharToMultiByte(CP_UTF8, 0, w, -1, out, size, NULL, NULL);
}

// World position of the head bone: the pawn's own (APawn::GetHeadBoneName), else HeadBoneName from the ini.
// 0 when none is found.
static int HeadBone(uint8_t* pawn, Vec* out)
{
    int name = *(int*)(pawn + PAWN_HEADBONE);
    void* mesh = *(void**)(pawn + ACTOR_MESH);
    if (!Readable(mesh, 4) || !pIsA(mesh, pSkelMeshClass)) return 0;
    void* inst = ((GetInstFn)(*(void***)mesh)[MESH_GETINST])(mesh, pawn);
    if (!Readable(inst, 4)) return 0;
    BonePosFn bonePos = (BonePosFn)(*(void***)inst)[INST_BONEPOS];

    int index = name ? pMatchBone(inst, name) : -1;
    if (index >= 0 && bonePos(inst, index, out)) return 1;

    if (strcmp(g_boneNameText, cfg.boneName))   // ini changed: look the name up again
    {
        wchar_t w[64];
        snprintf(g_boneNameText, sizeof(g_boneNameText), "%s", cfg.boneName);
        MultiByteToWideChar(CP_UTF8, 0, cfg.boneName, -1, w, 64);
        g_boneName = 0;
        if (cfg.boneName[0] && pNameInit) pNameInit(&g_boneName, w, 0);
    }
    int indexIni = g_boneName ? pMatchBone(inst, g_boneName) : -1;
    if (indexIni >= 0 && bonePos(inst, indexIni, out)) return 1;
    static int warned;
    if (!warned) { warned = 1; Log("head bone not found (nor HeadBoneName %s): HeadZ is used", cfg.boneName); }
    return 0;
}

// ------------------------------------------------------------------ idle pose

static void* PawnInstance(uint8_t* pawn)
{
    void* mesh = *(void**)(pawn + ACTOR_MESH);
    if (!Readable(mesh, 4) || !pIsA(mesh, pSkelMeshClass)) return NULL;
    void* inst = ((GetInstFn)(*(void***)mesh)[MESH_GETINST])(mesh, pawn);
    return Readable(inst, INST_NUMCHAN + 4) ? inst : NULL;
}

static uint8_t* Channels(void* inst, int* count)
{
    int n = *(int*)((uint8_t*)inst + INST_NUMCHAN);
    uint8_t* ch = *(uint8_t**)((uint8_t*)inst + INST_CHANNELS);
    if (n <= 0 || n > MAX_CHAN || !Readable(ch, (size_t)n * CHAN_SIZE)) return NULL;
    *count = n;
    return ch;
}

// 1 when text contains one of the comma separated words of list (case ignored).
static int ContainsAny(const char* text, const char* list)
{
    char word[64];
    while (*list)
    {
        int k = 0;
        while (*list == ',' || *list == ' ') list++;
        while (*list && *list != ',' && k < (int)sizeof(word) - 1) word[k++] = *list++;
        while (k > 0 && word[k - 1] == ' ') k--;
        word[k] = 0;
        if (!k) continue;
        for (const char* p = text; *p; p++)
            if (!_strnicmp(p, word, k)) return 1;
    }
    return 0;
}

// Copies the channels while the character has stood still for a second in an idle animation.
static void TrackIdle(uint8_t* pawn, void* inst, DWORD now)
{
    int n;
    uint8_t* ch = Channels(inst, &n);
    if (!ch) return;
    const float* loc = (const float*)(pawn + ACTOR_LOCATION);
    int seq = *(int*)(ch + CHAN_SEQ);
    int moved = fabsf(loc[0] - g_lastLoc[0]) > 0.05f || fabsf(loc[1] - g_lastLoc[1]) > 0.05f
             || fabsf(loc[2] - g_lastLoc[2]) > 0.05f;
    memcpy(g_lastLoc, loc, sizeof(g_lastLoc));
    if (seq != g_lastSeq)
    {
        g_lastSeq = seq;
        NameText(seq, g_seqName, sizeof(g_seqName));
        moved = 1;
    }
    if (moved) { g_stillSince = now; return; }
    if (now - g_stillSince < 1000) return;
    if (!ContainsAny(g_seqName, cfg.poseMatch) || ContainsAny(g_seqName, cfg.poseExclude)) return;

    if (!g_idle.valid || g_idle.seq != seq)
        Log("idle pose: %s (%d channels, frame %.3f, rate %.3f)", g_seqName, n, *(float*)(ch + CHAN_FRAME),
            *(float*)(ch + CHAN_RATE));
    memcpy(g_idle.data, ch, CHAN_SIZE);
    g_idle.count = 1;
    g_idle.seq = seq;
    g_idle.time = now;
    g_idle.valid = 1;
    snprintf(g_idle.name, sizeof(g_idle.name), "%s", g_seqName);
}

static int CanPose(void* inst)
{
    int n;
    return cfg.pose && g_idle.valid && inst && Channels(inst, &n) && n >= g_idle.count;
}

// Puts the idle channels in place in inst (its live ones saved), the frame moved on by the time since the copy.
// The GetFrame hook poses any other instance computed in the portrait too, and clears the main instance's
// stamp before each one.
static void PoseInstance(void* inst)
{
    for (int i = 0; i < g_posedCount; i++)
        if (g_posed[i].inst == inst) { memset((uint8_t*)inst + INST_STAMP, 0, 8); return; }
    int n;
    uint8_t* ch = Channels(inst, &n);
    if (!ch || n < g_idle.count || g_posedCount >= MAX_POSED) return;
    g_posed[g_posedCount].inst = inst;
    g_posed[g_posedCount].count = n;
    memcpy(g_posed[g_posedCount].data, ch, (size_t)n * CHAN_SIZE);
    g_posedCount++;
    memcpy(ch, g_idle.data, (size_t)g_idle.count * CHAN_SIZE);
    *(int*)((uint8_t*)inst + INST_NUMCHAN) = g_idle.count;
    *(float*)(ch + CHAN_FRAME) = g_poseFrame;
    memset((uint8_t*)inst + INST_STAMP, 0, 8);   // the pose is computed again
}

static void StartPose(void* inst, DWORD now)
{
    float f = *(float*)(g_idle.data + CHAN_FRAME)
            + (float)(now - g_idle.time) * 0.001f * *(float*)(g_idle.data + CHAN_RATE);
    g_poseFrame = f - floorf(f);
    g_poseMain = inst;
    g_posedCount = 0;
    PoseInstance(inst);
    g_posing = 1;
}

// Puts the live channels back; the cached poses are the idle ones: computed again when used.
static void EndPose(void)
{
    g_posing = 0;
    for (int i = 0; i < g_posedCount; i++)
    {
        int n;
        *(int*)((uint8_t*)g_posed[i].inst + INST_NUMCHAN) = g_posed[i].count;
        uint8_t* ch = Channels(g_posed[i].inst, &n);
        if (ch && n == g_posed[i].count) memcpy(ch, g_posed[i].data, (size_t)n * CHAN_SIZE);
        memset((uint8_t*)g_posed[i].inst + INST_STAMP, 0, 8);
    }
    g_posedCount = 0;
    g_poseMain = NULL;
}

// ------------------------------------------------------------------ level plate

static void* g_levelTex;
static int g_levelW, g_levelH;       // plate size in pixels
static char g_levelKey[256];

static int PawnLevel(void* pawn)
{
    if (!pGetUser) return 0;
    uint8_t* user = (uint8_t*)pGetUser(NULL, *(int*)((uint8_t*)pawn + PAWN_USERID));
    if (!Readable(user, USER_LEVEL + 4)) return 0;
    int level = *(int*)(user + USER_LEVEL);
    return level > 0 && level < 1000 ? level : 0;
}

// Straight alpha "over": src (0xAARRGGBB) with extra coverage a, on dst.
static uint32_t Over(uint32_t dst, uint32_t src, float a)
{
    float sa = (float)(src >> 24) / 255.0f * a, da = (float)(dst >> 24) / 255.0f;
    float oa = sa + da * (1.0f - sa);
    if (oa <= 0.0f) return 0;
    uint32_t out = (uint32_t)(oa * 255.0f + 0.5f) << 24;
    for (int sh = 0; sh < 24; sh += 8)
    {
        float sc = (float)((src >> sh) & 0xff), dc = (float)((dst >> sh) & 0xff);
        out |= (uint32_t)((sc * sa + dc * da * (1.0f - sa)) / oa + 0.5f) << sh;
    }
    return out;
}

// Plate with the level: a pill (frame colors, background color) and the text with a dark outline.
static void* LevelTexture(const char* text)
{
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) return NULL;
    HFONT font = CreateFontA(-cfg.levelFontSize, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, cfg.levelFont);
    HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE ext = { 0, 0 };
    int len = (int)strlen(text);
    GetTextExtentPoint32A(dc, text, len, &ext);
    int h = ext.cy + 4, w = ext.cx + 14;
    if (w < h * 3 / 2) w = h * 3 / 2;
    void* tex = NULL;
    uint32_t* bits = NULL;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    uint8_t* glyph = (uint8_t*)calloc((size_t)w * h, 1);
    if (bmp && bits && glyph)
    {
        HGDIOBJ oldBmp = SelectObject(dc, bmp);
        memset(bits, 0, (size_t)w * h * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        TextOutA(dc, (w - ext.cx) / 2, (h - ext.cy) / 2, text, len);
        GdiFlush();
        for (int i = 0; i < w * h; i++) glyph[i] = (uint8_t)(bits[i] & 0xff);   // white on black: coverage
        SelectObject(dc, oldBmp);

        int t = 16;
        while (t < w || t < h) t <<= 1;
        tex = pConstruct(pTexClass(), pTransient(), 0, 0, NULL, pGError ? *pGError : NULL, NULL);
        if (tex)
        {
            *((uint8_t*)tex + TEX_FORMAT) = TEXF_RGBA8;
            pTexInit(tex, t, t);
            uint8_t* mips = *(uint8_t**)((uint8_t*)tex + TEX_MIPS);
            int count = *(int*)((uint8_t*)tex + TEX_MIPS + 4);
            uint32_t* px = count > 0 && Readable(mips, MIP_SIZE + 4) ? *(uint32_t**)(mips + MIP_DATA) : NULL;
            int size = px ? *(int*)(mips + MIP_SIZE) : 0;
            if (!px || size != t * t * 4 || !Readable(px, size)) { Log("level texture: unexpected mip"); tex = NULL; }
            else
            {
                memset(px, 0, (size_t)size);
                float r = h * 0.5f;
                for (int j = 0; j < h; j++)
                    for (int i = 0; i < w; i++)
                    {
                        // Pill: distance from its edge (> 0 inside).
                        float dx = fabsf(i + 0.5f - w * 0.5f) - (w * 0.5f - r), dy = fabsf(j + 0.5f - r);
                        if (dx < 0.0f) dx = 0.0f;
                        float d = r - sqrtf(dx * dx + dy * dy);
                        uint32_t c = 0;
                        c = Over(c, cfg.frameOutline, Cover(d));
                        c = Over(c, cfg.frameColor, Cover(d - 1.0f));
                        c = Over(c, cfg.background | 0xFF000000u, Cover(d - 2.0f));
                        int edge = 0;   // text outline: the most covered neighbor
                        for (int v = -1; v <= 1; v++)
                            for (int u = -1; u <= 1; u++)
                            {
                                int ii = i + u, jj = j + v;
                                if (ii >= 0 && jj >= 0 && ii < w && jj < h && glyph[jj * w + ii] > edge)
                                    edge = glyph[jj * w + ii];
                            }
                        c = Over(c, cfg.frameOutline | 0xFF000000u, (float)edge / 255.0f);
                        c = Over(c, cfg.levelColor, (float)glyph[j * w + i] / 255.0f);
                        px[j * t + i] = c;
                    }
                pParseParms(tex, L"bAlphaTexture=True bMasked=False LODSet=LODSET_Interface");
                pAddToRoot(tex);
                g_levelW = w;
                g_levelH = h;
            }
        }
    }
    free(glyph);
    if (bmp) DeleteObject(bmp);
    SelectObject(dc, oldFont);
    if (font) DeleteObject(font);
    DeleteDC(dc);
    return tex;
}

// Draws the level plate centered on the bottom of the box; its rectangle (for the mouse) in *plate.
static void DrawLevel(void* canvas, void* pawn, int x, int y, int s, RECT* plate)
{
    SetRectEmpty(plate);
    int level = cfg.showLevel ? PawnLevel(pawn) : 0;
    if (!level) return;
    char text[48], key[256];
    snprintf(text, sizeof(text), cfg.levelFormat, level);
    snprintf(key, sizeof(key), "%s|%s|%d|%08x|%08x|%08x|%08x", text, cfg.levelFont, cfg.levelFontSize,
             cfg.levelColor, cfg.background, cfg.frameColor, cfg.frameOutline);
    if (!g_levelTex || strcmp(key, g_levelKey))
    {
        if (g_levelTex && pRemoveFromRoot) pRemoveFromRoot(g_levelTex);
        g_levelTex = LevelTexture(text);
        snprintf(g_levelKey, sizeof(g_levelKey), "%s", key);
        Log("level plate: \"%s\" (%dx%d)", text, g_levelW, g_levelH);
    }
    if (!g_levelTex) return;
    int px = x + (s - g_levelW) / 2, py = y + s - g_levelH / 2 + cfg.levelOffsetY;
    DrawTextureFn draw = (DrawTextureFn)(*(void***)canvas)[CANVAS_DRAWTEX];
    draw(canvas, px, py, g_levelW, g_levelH, 0.0f, 0.0f, (float)g_levelW, (float)g_levelH, g_levelTex, 255, 1);
    SetRect(plate, px, py, px + g_levelW, py + g_levelH);
}

// ------------------------------------------------------------------ moving with the mouse

static HWND g_hwnd;
static WNDPROC g_oldProc;
static DWORD g_lastFind;
static RECT g_box, g_plate;          // where the box and the plate were drawn (render target pixels)
static int g_rtW, g_rtH;
static int g_pressing, g_dragging, g_dragDX, g_dragDY, g_pressX, g_pressY;
#define DRAG_START 4                 // pixels the mouse moves, button down, before a click becomes a drag
#define NW_SELFTARGET_RVA 0x14c600   // nwindow.dll: the work of UIScript RequestSelfTarget (thiscall, no args)
#define NW_SELFTARGET_THIS 0x3663bc  // nwindow.dll: pointer to its object

// Targets the player, as RequestSelfTarget does. The function is checked by its first bytes.
static void SelfTarget(void)
{
    static const uint8_t start[] = { 0x83, 0xec, 0x10, 0x53, 0x55, 0x56, 0x8b, 0xf1 };
    uint8_t* nw = (uint8_t*)GetModuleHandleA("nwindow.dll");
    if (!nw) { Log("self target: nwindow.dll not loaded"); return; }
    uint8_t* fn = nw + NW_SELFTARGET_RVA;
    void** self = (void**)(nw + NW_SELFTARGET_THIS);
    if (!Readable(fn, sizeof(start)) || memcmp(fn, start, sizeof(start)) || !Readable(self, 4) || !*self)
    {
        Log("self target: nwindow.dll function not found");
        return;
    }
    ((VoidFn)fn)(*self);
}

static int HitPortrait(int x, int y)
{
    POINT p = { x, y };
    if (PtInRect(&g_plate, p)) return 1;
    int s = g_box.right - g_box.left;
    if (s <= 0 || !PtInRect(&g_box, p)) return 0;
    if (cfg.shape != 1) return 1;
    float h = s * 0.5f;
    return fabsf(x - g_box.left - h) + fabsf(y - g_box.top - h) <= h;
}

// Mouse position of a message in render target pixels (the client area may be scaled).
static void MousePos(HWND hwnd, LPARAM lp, int* x, int* y)
{
    RECT r;
    *x = (short)LOWORD(lp);
    *y = (short)HIWORD(lp);
    if (GetClientRect(hwnd, &r) && r.right > 0 && r.bottom > 0 && g_rtW > 0 && g_rtH > 0)
    {
        *x = *x * g_rtW / r.right;
        *y = *y * g_rtH / r.bottom;
    }
}

static void SavePosition(void)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", cfg.posX);
    WritePrivateProfileStringA("PlayerFace", "PosX", buf, g_ini);
    snprintf(buf, sizeof(buf), "%d", cfg.posY);
    WritePrivateProfileStringA("PlayerFace", "PosY", buf, g_ini);
    Log("moved to %d, %d", cfg.posX, cfg.posY);
}

static LRESULT CALLBACK PortraitWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    int x, y;
    switch (msg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (!cfg.enabled) break;
        MousePos(hwnd, lp, &x, &y);
        if (!HitPortrait(x, y)) break;
        g_pressing = 1;
        g_pressX = x;
        g_pressY = y;
        g_dragDX = x - g_box.left;
        g_dragDY = y - g_box.top;
        SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (!g_pressing) break;
        MousePos(hwnd, lp, &x, &y);
        if (!g_dragging)
        {
            if (!cfg.draggable || (abs(x - g_pressX) <= DRAG_START && abs(y - g_pressY) <= DRAG_START)) return 0;
            g_dragging = 1;
        }
        {
            int s = g_box.right - g_box.left, nx = x - g_dragDX, ny = y - g_dragDY;
            if (nx > g_rtW - s) nx = g_rtW - s;
            if (ny > g_rtH - s) ny = g_rtH - s;
            cfg.posX = nx < 0 ? 0 : nx;
            cfg.posY = ny < 0 ? 0 : ny;
        }
        return 0;
    case WM_LBUTTONUP:
        if (!g_pressing) break;
        g_pressing = 0;
        ReleaseCapture();
        if (g_dragging) { g_dragging = 0; SavePosition(); }
        else SelfTarget();
        return 0;
    case WM_CAPTURECHANGED:
        if (g_pressing && (HWND)lp != hwnd)
        {
            g_pressing = 0;
            if (g_dragging) { g_dragging = 0; SavePosition(); }
        }
        break;
    }
    return CallWindowProcW(g_oldProc, hwnd, msg, wp, lp);
}

static BOOL CALLBACK PickWindow(HWND hwnd, LPARAM lp)
{
    RECT r, best;
    HWND* pick = (HWND*)lp;
    if (!IsWindowVisible(hwnd) || !GetClientRect(hwnd, &r)) return TRUE;
    if (!*pick || (GetClientRect(*pick, &best) && r.right * r.bottom > best.right * best.bottom)) *pick = hwnd;
    return TRUE;
}

// The game window: the largest visible window of this (the render) thread. Subclassed once found.
static void SubclassWindow(void)
{
    if (g_hwnd) return;
    DWORD now = GetTickCount();
    if (now - g_lastFind < 1000) return;
    g_lastFind = now;
    HWND pick = NULL;
    EnumThreadWindows(GetCurrentThreadId(), PickWindow, (LPARAM)&pick);
    if (!pick) return;
    g_oldProc = (WNDPROC)SetWindowLongPtrW(pick, GWLP_WNDPROC, (LONG_PTR)PortraitWndProc);
    if (!g_oldProc) { Log("subclass of the game window failed (%lu)", GetLastError()); return; }
    g_hwnd = pick;
    char cls[64] = "";
    GetClassNameA(pick, cls, sizeof(cls));
    Log("game window: %s", cls);
}

// ------------------------------------------------------------------ portrait light

// FDynamicLight (as the engine's editor makes one for its mesh viewer): +0x00 ALight*, +0x14 direction of the
// rays, +0x34 kind (2), +0x38 color (FPlane). The ALight is a transient one with LightEffect (+0x3bd) =
// LE_Sunlight (0x13): a directional light.
#define DL_ACTOR       0x00
#define DL_DIRECTION   0x14
#define DL_COLOR       0x38
#define LIGHT_EFFECT   0x3bd
#define LE_SUNLIGHT    0x13
#define RI_SETAMBIENT  (0x20 / 4)    // FRenderInterface::SetAmbientLight(FColor)
#define RI_VTABLE_SLOTS 256

typedef void (THISCALL *LightCtorFn)(void* dl, void* light);
typedef void (THISCALL *SetAmbientFn)(void* ri, uint32_t color);
static LightCtorFn pLightCtor;
static void* pLightClass;
static __attribute__((aligned(16))) uint8_t g_light[0x100];
static struct { void* element; void* next; } g_lightList = { g_light, NULL };
static int g_lightReady;             // 1 = made, -1 = failed
static void* g_riVtable[RI_VTABLE_SLOTS];
static SetAmbientFn g_origSetAmbient;

static int MakeLight(void)
{
    if (g_lightReady) return g_lightReady > 0;
    g_lightReady = -1;
    if (!pLightCtor || !pLightClass) return 0;
    void* actor = pConstruct(pLightClass, pTransient(), 0, 0, NULL, pGError ? *pGError : NULL, NULL);
    if (!actor || !Readable(actor, LIGHT_EFFECT + 1)) { Log("portrait light: no ALight"); return 0; }
    pAddToRoot(actor);
    *((uint8_t*)actor + LIGHT_EFFECT) = LE_SUNLIGHT;
    pLightCtor(g_light, NULL);
    *(void**)(g_light + DL_ACTOR) = actor;
    g_lightReady = 1;
    Log("portrait light ready");
    return 1;
}

// Direction and color of the light for this portrait: from the camera side, turned by LightYaw around the
// face and coming down by LightPitch.
static void SetLight(float fx, float fy)
{
    float yaw = cfg.lightYaw * (3.14159265f / 180.0f), pitch = cfg.lightPitch * (3.14159265f / 180.0f);
    float c = cosf(yaw), s = sinf(yaw);
    float* dir = (float*)(g_light + DL_DIRECTION);
    dir[0] = (fx * c - fy * s) * cosf(pitch);
    dir[1] = (fx * s + fy * c) * cosf(pitch);
    dir[2] = -sinf(pitch);
    float* color = (float*)(g_light + DL_COLOR);
    color[0] = (float)((cfg.lightColor >> 16) & 0xff) / 255.0f * cfg.lightBrightness;
    color[1] = (float)((cfg.lightColor >> 8) & 0xff) / 255.0f * cfg.lightBrightness;
    color[2] = (float)(cfg.lightColor & 0xff) / 255.0f * cfg.lightBrightness;
    color[3] = 1.0f;
}

static void THISCALL HkSetAmbient(void* ri, uint32_t color)
{
    (void)color;
    g_origSetAmbient(ri, cfg.ambient);
}

// The render interface takes the portrait's ambient color while the actor is drawn: its vtable is swapped for
// a copy (as the render target's for the aspect).
static void** SwapAmbient(void* ri)
{
    void** riv = *(void***)ri;
    if (!Readable(riv, sizeof(g_riVtable))) return NULL;
    memcpy(g_riVtable, riv, sizeof(g_riVtable));
    g_origSetAmbient = (SetAmbientFn)riv[RI_SETAMBIENT];
    g_riVtable[RI_SETAMBIENT] = (void*)HkSetAmbient;
    *(void***)ri = g_riVtable;
    return riv;
}

// ------------------------------------------------------------------ images from files

// Frame and level plate images (PNG, BMP, JPG, GIF) read with GDI+ (flat API, loaded at run time): built into the
// DLL, or files in the system folder. Their pixels go into a power of two texture, the image in its top-left
// corner.
static const uint8_t kSkinPng[] = {
#embed "../skin/SW_PawnBG.png"
};
static const uint8_t kLevelPng[] = {
#embed "../skin/SW_PawnLevel.png"
};
static const uint8_t kDigitsPng[] = {
#embed "../skin/levelDigits.png"
};

typedef struct { UINT32 version; void* debugCallback; BOOL noBackgroundThread, noExternalCodecs; } GpStartupInput;
typedef struct { UINT width, height; INT stride, format; void* scan0; UINT_PTR reserved; } GpBitmapData;
typedef struct { INT x, y, width, height; } GpRect;
typedef int (WINAPI *GpStartupFn)(ULONG_PTR*, const GpStartupInput*, void*);
typedef int (WINAPI *GpFromFileFn)(const WCHAR*, void**);
typedef int (WINAPI *GpFromStreamFn)(void* stream, void**);
typedef void* (WINAPI *MemStreamFn)(const BYTE*, UINT);   // shlwapi SHCreateMemStream: an IStream
typedef int (WINAPI *GpSizeFn)(void*, UINT*);
typedef int (WINAPI *GpLockFn)(void*, const GpRect*, UINT, INT, GpBitmapData*);
typedef int (WINAPI *GpUnlockFn)(void*, GpBitmapData*);
typedef int (WINAPI *GpDisposeFn)(void*);
#define GP_FORMAT_32BPP_ARGB 0x26200a
#define GP_LOCK_READ 1

typedef struct
{
    char path[MAX_PATH];             // as given in the ini: empty = built-in image, "none" = no image
    int ready;                       // path has been loaded
    void* tex;
    int w, h;
} Image;

static Image g_skin, g_levelBg, g_digits;

// Pixels of an image file in the system folder (name) or in memory (data, size) as 0xAARRGGBB (straight
// alpha); free() them.
static uint32_t* LoadPixels(const char* name, const uint8_t* data_, UINT size, int* w, int* h)
{
    static GpFromFileFn fromFile;
    static GpFromStreamFn fromStream;
    static MemStreamFn memStream;
    static GpSizeFn width, height;
    static GpLockFn lock;
    static GpUnlockFn unlock;
    static GpDisposeFn dispose;
    static int started;
    if (!started)
    {
        started = -1;
        HMODULE gp = LoadLibraryA("gdiplus.dll");
        GpStartupFn startup = gp ? (GpStartupFn)GetProcAddress(gp, "GdiplusStartup") : NULL;
        fromFile = gp ? (GpFromFileFn)GetProcAddress(gp, "GdipCreateBitmapFromFile") : NULL;
        width = gp ? (GpSizeFn)GetProcAddress(gp, "GdipGetImageWidth") : NULL;
        height = gp ? (GpSizeFn)GetProcAddress(gp, "GdipGetImageHeight") : NULL;
        lock = gp ? (GpLockFn)GetProcAddress(gp, "GdipBitmapLockBits") : NULL;
        unlock = gp ? (GpUnlockFn)GetProcAddress(gp, "GdipBitmapUnlockBits") : NULL;
        dispose = gp ? (GpDisposeFn)GetProcAddress(gp, "GdipDisposeImage") : NULL;
        fromStream = gp ? (GpFromStreamFn)GetProcAddress(gp, "GdipCreateBitmapFromStream") : NULL;
        HMODULE shl = LoadLibraryA("shlwapi.dll");
        memStream = shl ? (MemStreamFn)GetProcAddress(shl, "SHCreateMemStream") : NULL;
        if (!memStream && shl) memStream = (MemStreamFn)GetProcAddress(shl, (LPCSTR)12);   // by ordinal before Vista
        ULONG_PTR token;
        GpStartupInput in = { 1, NULL, FALSE, FALSE };
        if (startup && fromFile && width && height && lock && unlock && dispose && startup(&token, &in, NULL) == 0)
            started = 1;
        else
            Log("GDI+ not available: no images");
    }
    if (started < 0) return NULL;

    char path[MAX_PATH];
    void* bmp = NULL;
    void* stream = NULL;
    if (name)
    {
        WCHAR wpath[MAX_PATH];
        snprintf(path, sizeof(path), "%s%s", g_dir, name);
        MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH);
        if (fromFile(wpath, &bmp) != 0 || !bmp) { Log("image not read: %s", path); return NULL; }
    }
    else
    {
        snprintf(path, sizeof(path), "built-in");
        stream = fromStream && memStream ? memStream(data_, size) : NULL;
        if (!stream || fromStream(stream, &bmp) != 0 || !bmp)
        {
            Log("built-in image not read");
            if (stream) (*(ULONG (WINAPI***)(void*))stream)[2](stream);   // IUnknown::Release
            return NULL;
        }
    }
    UINT iw = 0, ih = 0;
    width(bmp, &iw);
    height(bmp, &ih);
    uint32_t* px = NULL;
    GpBitmapData data;
    GpRect rect = { 0, 0, (INT)iw, (INT)ih };
    if (iw > 0 && ih > 0 && iw <= 1024 && ih <= 1024
        && lock(bmp, &rect, GP_LOCK_READ, GP_FORMAT_32BPP_ARGB, &data) == 0)
    {
        px = (uint32_t*)malloc((size_t)iw * ih * 4);
        for (UINT j = 0; px && j < ih; j++)
            memcpy(px + (size_t)j * iw, (uint8_t*)data.scan0 + (size_t)j * data.stride, (size_t)iw * 4);
        unlock(bmp, &data);
        *w = (int)iw;
        *h = (int)ih;
    }
    else
        Log("image %s: %ux%u not usable (1024 x 1024 at most)", path, iw, ih);
    dispose(bmp);
    if (stream) (*(ULONG (WINAPI***)(void*))stream)[2](stream);   // IUnknown::Release
    return px;
}

// Texture of an image: the file named in the ini, the built-in one (data, size) when the name is empty, none
// for "none". Made again when the name in the ini changes.
static void UpdateImage(Image* img, const char* name, const uint8_t* data_, UINT size)
{
    if (img->ready && !strcmp(img->path, name)) return;
    if (img->tex && pRemoveFromRoot) pRemoveFromRoot(img->tex);
    img->tex = NULL;
    img->ready = 1;
    snprintf(img->path, sizeof(img->path), "%s", name);
    if (!_stricmp(name, "none")) return;
    int w = 0, h = 0;
    uint32_t* src = LoadPixels(name[0] ? name : NULL, data_, size, &w, &h);
    if (!src) return;
    int t = 16;
    while (t < w || t < h) t <<= 1;
    void* tex = pConstruct(pTexClass(), pTransient(), 0, 0, NULL, pGError ? *pGError : NULL, NULL);
    if (tex)
    {
        *((uint8_t*)tex + TEX_FORMAT) = TEXF_RGBA8;
        pTexInit(tex, t, t);
        uint8_t* mips = *(uint8_t**)((uint8_t*)tex + TEX_MIPS);
        int count = *(int*)((uint8_t*)tex + TEX_MIPS + 4);
        uint32_t* px = count > 0 && Readable(mips, MIP_SIZE + 4) ? *(uint32_t**)(mips + MIP_DATA) : NULL;
        int size = px ? *(int*)(mips + MIP_SIZE) : 0;
        if (!px || size != t * t * 4 || !Readable(px, size)) { Log("image texture: unexpected mip"); tex = NULL; }
        else
        {
            memset(px, 0, (size_t)size);
            for (int j = 0; j < h; j++) memcpy(px + (size_t)j * t, src + (size_t)j * w, (size_t)w * 4);
            pParseParms(tex, L"bAlphaTexture=True bMasked=False LODSet=LODSET_Interface");
            pAddToRoot(tex);
            img->tex = tex;
            img->w = w;
            img->h = h;
            Log("image %s: %dx%d", name[0] ? name : "built-in", w, h);
        }
    }
    free(src);
}

// Draws the part (u, v, ul, vl) of an image at (x, y), scaled by k.
static void DrawImagePart(void* canvas, const Image* img, float x, float y, float k, int u, int v, int ul, int vl)
{
    if (!img->tex) return;
    DrawTextureFn draw = (DrawTextureFn)(*(void***)canvas)[CANVAS_DRAWTEX];
    int ix = (int)floorf(x + 0.5f), iy = (int)floorf(y + 0.5f);
    int w = (int)floorf(x + ul * k + 0.5f) - ix, h = (int)floorf(y + vl * k + 0.5f) - iy;
    draw(canvas, ix, iy, w, h, (float)u, (float)v, (float)ul, (float)vl, img->tex, 255, 1);
}

// Level of the skin: LevelImage and the digits of DigitsImage, laid out in SkinImage pixels from (ox, oy),
// scaled by k. The rectangle of LevelImage (for the mouse) in *plate.
static void DrawSkinLevel(void* canvas, void* pawn, float ox, float oy, float k, RECT* plate)
{
    SetRectEmpty(plate);
    int level = cfg.showLevel ? PawnLevel(pawn) : 0;
    if (!level) return;
    if (g_levelBg.tex)
    {
        float lx = ox + cfg.levelImageX * k, ly = oy + cfg.levelImageY * k;
        DrawImagePart(canvas, &g_levelBg, lx, ly, k, 0, 0, g_levelBg.w, g_levelBg.h);
        SetRect(plate, (int)lx, (int)ly, (int)(lx + g_levelBg.w * k), (int)(ly + g_levelBg.h * k));
    }
    if (!g_digits.tex) return;
    char text[16];
    int n = snprintf(text, sizeof(text), "%d", level);
    // Centered on DigitsX and on the middle of the row at DigitsY, DigitScale times the size.
    float ds = cfg.digitScale;
    float width = (float)(cfg.digitW + (n - 1) * cfg.digitAdvance) * ds;
    float top = cfg.digitsY + cfg.digitH * 0.5f * (1.0f - ds);
    for (int i = 0; i < n; i++)
    {
        float dx = ox + (cfg.digitsX - width * 0.5f + i * cfg.digitAdvance * ds) * k;
        DrawImagePart(canvas, &g_digits, dx, oy + top * k, k * ds, (text[i] - '0') * cfg.digitW, 0,
                      cfg.digitW, cfg.digitH);
    }
}

// ------------------------------------------------------------------ portrait

static void DrawPortrait(void* canvas)
{
    uint8_t* vp = *(uint8_t**)((uint8_t*)canvas + CANVAS_VIEWPORT);
    if (!Readable(vp, VP_RI + 4)) return;
    uint8_t* pc = *(uint8_t**)(vp + VP_ACTOR);
    if (!Readable(pc, PC_FOVANGLE + 4)) return;
    uint8_t* pawn = *(uint8_t**)(pc + PC_PAWN);
    if (!Readable(pawn, PAWN_HEADBONE + 4)) return;
    void* ri = *(void**)(vp + VP_RI);
    if (!Readable(ri, 4)) return;
    void** riv = *(void***)ri;
    void* rt = vp + VP_RENDERTARGET;
    void** rtv = *(void***)rt;
    if (!Readable(riv, 0x20) || !Readable(rtv, sizeof(g_rtVtable))) return;

    int screenW = ((SizeFn)rtv[RT_GETWIDTH])(rt), screenH = ((SizeFn)rtv[RT_GETHEIGHT])(rt);
    if (screenW <= 0 || screenH <= 0) return;
    int s = cfg.size;
    int x = cfg.posX >= 0 ? cfg.posX : screenW + cfg.posX - s;
    int y = cfg.posY >= 0 ? cfg.posY : screenH + cfg.posY - s;
    if (x < 0 || y < 0 || x + s > screenW || y + s > screenH) return;

    const float* loc = (const float*)(pawn + ACTOR_LOCATION);
    const int* rot = (const int*)(pawn + ACTOR_ROTATION);
    float yaw = (float)(rot[1] & 0xffff) * (6.2831853f / 65536.0f);
    float fx = cosf(yaw), fy = sinf(yaw);            // forward
    DWORD now = GetTickCount();

    void* inst = PawnInstance(pawn);
    if (inst) TrackIdle(pawn, inst, now);
    int posed = CanPose(inst);

    // Aimed point: the head in the idle pose (measured in the last portrait), the live head bone, or a fixed
    // height above the pawn location.
    Vec head;
    int bone = cfg.headBone && HeadBone(pawn, &head);
    if (posed && cfg.headBone && g_headLocalOk)
    {
        head.x = loc[0] + g_headLocal.x * fx - g_headLocal.y * fy;
        head.y = loc[1] + g_headLocal.x * fy + g_headLocal.y * fx;
        head.z = loc[2] + g_headLocal.z;
        bone = 1;
    }
    if (bone) head.z += cfg.faceZ;
    else { head.x = loc[0]; head.y = loc[1]; head.z = loc[2] + cfg.headZ; }

    // Camera in front of the face, looking back at it.
    float lx = -fy, ly = fx;                         // left (UE: X forward, Y right, Z up)
    float cx = head.x + fx * cfg.distance - lx * cfg.sideOffset;
    float cy = head.y + fy * cfg.distance - ly * cfg.sideOffset;
    float cz = head.z + cfg.camZ;
    int camYaw = (int)(atan2f(head.y - cy, head.x - cx) * (65536.0f / 6.2831853f))
               + (int)(cfg.yawOffset * 65536.0f / 360.0f);
    int camPitch = (int)(cfg.pitch * 65536.0f / 360.0f);

    // Skin image: its diamond (SkinX, SkinY, SkinRadius) on the box. Otherwise the drawn background and frame.
    UpdateImage(&g_skin, cfg.skinImage, kSkinPng, sizeof(kSkinPng));
    UpdateImage(&g_levelBg, cfg.levelImage, kLevelPng, sizeof(kLevelPng));
    UpdateImage(&g_digits, cfg.digitsImage, kDigitsPng, sizeof(kDigitsPng));
    int skin = g_skin.tex != NULL;
    float k = s * 0.5f / cfg.skinRadius;
    float ox = x + s * 0.5f - cfg.skinX * k, oy = y + s * 0.5f - cfg.skinY * k;
    float inset = (float)cfg.frameWidth * 0.5f * 1.41421356f;
    if (skin)
    {
        DrawImagePart(canvas, &g_skin, ox, oy, k, 0, 0, g_skin.w, g_skin.h);
        inset = cfg.skinBorder * k;
    }
    else
    {
        UpdateTextures(s);
        DrawBox(canvas, g_bgTex, x, y, s);
    }
    void* util = *(void**)((uint8_t*)canvas + CANVAS_UTIL);
    if (util) pUtilFlush(util);

    ((VoidFn)riv[RI_PUSHSTATE])(ri);
    ((SetViewportFn)riv[RI_SETVIEWPORT])(ri, x, y, s, s);
    if (cfg.clearZ || cfg.shape == 1 || skin) ClipDepth(ri, riv, x, y, s, inset);

    float savedFov = *(float*)(pc + PC_FOVANGLE);
    *(float*)(pc + PC_FOVANGLE) = cfg.fov;

    if (cfg.aspectFix)
    {
        memcpy(g_rtVtable, rtv, sizeof(g_rtVtable));
        g_rtVtable[RT_GETWIDTH] = (void*)BoxWidth;
        g_rtVtable[RT_GETHEIGHT] = (void*)BoxHeight;
        g_boxW = s;
        g_boxH = s;
        *(void***)rt = g_rtVtable;
    }
    pNodeInit(g_node, vp, rt, pawn, pc, cx, cy, cz, camPitch, camYaw, 0, cfg.fov);
    *(void***)rt = rtv;

    if (posed) StartPose(inst, now);
    void** riSaved = NULL;
    if (cfg.portraitLight && MakeLight())
    {
        float hx = head.x - cx, hy = head.y - cy, hl = sqrtf(hx * hx + hy * hy);
        SetLight(hl > 0.0f ? hx / hl : 1.0f, hl > 0.0f ? hy / hl : 0.0f);
        riSaved = SwapAmbient(ri);
    }
    // Bone controllers move bones on top of the animation: APawn::FaceRotation turns the head to the target with
    // SetBoneDirection (HeadForward), foot placement and scripts use SetBoneRotation / SetBoneLocation
    // (FixedPosture). The portrait pose leaves them out (counts 0 while it renders) and is computed again on both
    // sides. The damage reaction is APawn::SpineRotation: while the pawn's damage flag is set, it bends the spine
    // bone of the computed pose (and decays the reaction); the flag is cleared while the portrait renders.
    uint8_t* ib = (uint8_t*)inst;
    int dirs = -1, rots = -1, damage = 0;
    if (inst && Readable(ib + INST_NUMROTS, INST_NUMDIRS - INST_NUMROTS + 4))
    {
        if (cfg.headForward)
        {
            dirs = *(int*)(ib + INST_NUMDIRS);
            *(int*)(ib + INST_NUMDIRS) = 0;
        }
        if (cfg.fixedPosture && Readable(pawn + PAWN_DAMAGEACT, 4))
        {
            rots = *(int*)(ib + INST_NUMROTS);
            *(int*)(ib + INST_NUMROTS) = 0;
            damage = *(uint32_t*)(pawn + PAWN_DAMAGEACT) & 1;
            *(uint32_t*)(pawn + PAWN_DAMAGEACT) &= ~1u;
        }
        memset(ib + INST_STAMP, 0, 8);
    }
    g_rendering = 1;
    ((PtrFn)(*(void***)g_node)[NODE_RENDER])(g_node, ri);
    g_rendering = 0;
    if (riSaved) *(void***)ri = riSaved;
    pNodeFree(g_node);
    if (posed)
    {
        // The idle pose was just computed: keep where its head is, relative to the pawn, for the next camera.
        Vec h;
        if (cfg.headBone && HeadBone(pawn, &h))
        {
            float dx = h.x - loc[0], dy = h.y - loc[1];
            g_headLocal.x = dx * fx + dy * fy;
            g_headLocal.y = -dx * fy + dy * fx;
            g_headLocal.z = h.z - loc[2];
            g_headLocalOk = 1;
        }
        EndPose();
    }
    if (dirs >= 0 || rots >= 0)
    {
        if (dirs >= 0) *(int*)(ib + INST_NUMDIRS) = dirs;
        if (rots >= 0) *(int*)(ib + INST_NUMROTS) = rots;
        if (damage) *(uint32_t*)(pawn + PAWN_DAMAGEACT) |= 1u;
        memset(ib + INST_STAMP, 0, 8);
    }

    *(float*)(pc + PC_FOVANGLE) = savedFov;
    ((VoidFn)riv[RI_POPSTATE])(ri);
    if (skin) DrawSkinLevel(canvas, pawn, ox, oy, k, &g_plate);
    else
    {
        DrawBox(canvas, g_frameTex, x, y, s);        // over the actor, under the windows
        DrawLevel(canvas, pawn, x, y, s, &g_plate);
    }
    SetRect(&g_box, x, y, x + s, y + s);
    g_rtW = screenW;
    g_rtH = screenH;
}

// ------------------------------------------------------------------ hooks

static void THISCALL HkPostRender(void* master, void* canvas)
{
    DWORD now = GetTickCount();
    if (now - g_lastIni > 1000 && !g_dragging)
    {
        g_lastIni = now;
        LoadConfig();                                // live tuning of the ini
    }
    SubclassWindow();
    HookInput();
    SetRectEmpty(&g_box);                            // drawn again below, or not there for the mouse
    SetRectEmpty(&g_plate);

    if (cfg.enabled && canvas && !g_busy)
    {
        g_busy = 1;
        DrawPortrait(canvas);
        g_busy = 0;
    }
    pOrigPostRender(master, canvas);
}

static void THISCALL HkTargetName(void* c, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                  uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10)
{
    if (!g_rendering) pOrigTargetName(c, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
}

static void THISCALL HkDepthBar(void* c, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10)
{
    if (!g_rendering) pOrigDepthBar(c, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
}

static void THISCALL HkOptionName(void* c, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                  uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9)
{
    if (!g_rendering) pOrigOptionName(c, a1, a2, a3, a4, a5, a6, a7, a8, a9);
}

static void THISCALL HkCoordText(void* c, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                 uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11,
                                 uint32_t a12)
{
    if (!g_rendering) pOrigCoordText(c, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
}

static void THISCALL HkChat(void* actor, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    if (!g_rendering) pOrigChat(actor, a1, a2, a3, a4, a5);
}

// USkeletalMeshInstance::GetFrame(AActor*, FLevelSceneNode*, FVector*, INT, INT&, DWORD): computes the pose.
// In the portrait, every instance it runs for takes the idle pose.
static void THISCALL HkGetFrame(void* inst, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                uint32_t a6)
{
    if (g_posing)
    {
        if (Readable(inst, INST_NUMCHAN + 4)) PoseInstance(inst);
        if (g_poseMain) memset((uint8_t*)g_poseMain + INST_STAMP, 0, 8);
    }
    pOrigGetFrame(inst, a1, a2, a3, a4, a5, a6);
}

// USubSkeletalMeshInstance::DrawSection(FDynamicActor*, USkeletalMesh*, FLevelSceneNode*, const FMatrix&,
// TList<FProjectorRenderInfo*>*, FRenderInterface*, INT, INT, INT, FLOAT, EActorEffectType). In the portrait the
// kept bone matrices are dropped before (built from the idle pose) and after (built from the live one next frame).
static void THISCALL HkDrawSection(void* inst, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                   uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11)
{
    int drop = g_posing && Readable(inst, INST_BONEMATS_NUM + 4);
    if (drop) *(int*)((uint8_t*)inst + INST_BONEMATS_NUM) = 0;
    pOrigDrawSection(inst, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    if (drop) *(int*)((uint8_t*)inst + INST_BONEMATS_NUM) = 0;
}

// Vertex pool entry of a skin stream: with update set, its revision goes up and the device asks the stream for
// its vertices again (skinned then). In the portrait update is forced.
static void* __cdecl HkSkinPool(void* stream, int update)
{
    return pOrigSkinPool(stream, g_posing ? 1 : update);
}

// FDynamicActor::Render(FLevelSceneNode*, TList<FDynamicLight*>*, TList<FProjectorRenderInfo*>*,
// FRenderInterface*): in the portrait, the light list is the portrait's light.
static void THISCALL HkActorRender(void* dynActor, void* node, void* lights, void* projectors, void* ri)
{
    if (g_rendering && cfg.portraitLight && g_lightReady > 0) lights = &g_lightList;
    pOrigActorRender(dynActor, node, lights, projectors, ri);
}

// UWindowsViewport::CauseInputEvent(INT key, EInputAction action, FLOAT delta): the left mouse button (key 1)
// pressed (action 1) with the cursor on the box is swallowed until it is released (action 3).
static int g_swallowLeft;

static int CursorOnPortrait(void)
{
    POINT p;
    if (g_pressing) return 1;
    if (!g_hwnd || !GetCursorPos(&p) || !ScreenToClient(g_hwnd, &p)) return 0;
    int x, y;
    MousePos(g_hwnd, MAKELPARAM(p.x, p.y), &x, &y);
    return HitPortrait(x, y);
}

static int THISCALL HkCauseInput(void* viewport, int key, int action, float delta)
{
    if (key == 1 && cfg.enabled)
    {
        if (action == 1) g_swallowLeft = CursorOnPortrait();
        if (g_swallowLeft)
        {
            if (action == 3) g_swallowLeft = 0;
            return 1;
        }
    }
    return pOrigCauseInput(viewport, key, action, delta);
}

// WinDrv.dll may be loaded after the start: hooked from the render thread once it is there.
static void HookInput(void)
{
    static int done;
    static DWORD last;
    if (done) return;
    DWORD now = GetTickCount();
    if (now - last < 1000) return;
    last = now;
    HMODULE windrv = GetModuleHandleA("WinDrv.dll");
    if (!windrv) return;
    done = 1;
    void* target = (void*)GetProcAddress(windrv, "?CauseInputEvent@UWindowsViewport@@QAEHHW4EInputAction@@M@Z");
    if (!target) { Log("export not found: UWindowsViewport::CauseInputEvent"); return; }
    if (MH_CreateHook(target, (void*)HkCauseInput, (void**)&pOrigCauseInput) != MH_OK
        || MH_EnableHook(target) != MH_OK)
        Log("hook of UWindowsViewport::CauseInputEvent failed");
}

// ------------------------------------------------------------------ start

static void* Need(HMODULE mod, const char* name, int* ok)
{
    void* p = (void*)GetProcAddress(mod, name);
    if (!p) { Log("export not found: %s", name); *ok = 0; }
    return p;
}

static int Hook(void* target, void* detour, void** orig, const char* name)
{
    if (MH_CreateHook(target, detour, orig) == MH_OK && MH_EnableHook(target) == MH_OK) return 1;
    Log("hook of %s failed", name);
    return 0;
}

static DWORD WINAPI InitThread(LPVOID param)
{
    (void)param;
    HMODULE core = NULL, engine = NULL;
    for (int i = 0; i < 12000 && !(core = GetModuleHandleA("Core.dll")); i++) Sleep(5);
    for (int i = 0; i < 12000 && !(engine = GetModuleHandleA("Engine.dll")); i++) Sleep(5);
    if (!core || !engine) { Log("Core.dll / Engine.dll not loaded"); return 0; }

    // Other DLLs loaded with the game hook at start too (RankIcons.dll hooks UCanvas::DrawTargetName after
    // 1.5 s): let them finish first. Hooked after it, the skip below runs before its hook.
    Sleep(2500);

    int ok = 1;
    void* postRender = Need(engine, "?MasterProcessPostRender@UInteractionMaster@@QAEXPAVUCanvas@@@Z", &ok);
    void* targetName = Need(engine,
        "?DrawTargetName@UCanvas@@UAEXPAVFLevelSceneNode@@PAVFRenderInterface@@VFVector@@KPAUUser@@W4TargetRenderType@@W4L2FontType@@K@Z", &ok);
    void* optionName = Need(engine,
        "?DrawTargetOptionName@UCanvas@@UAEXPAVFLevelSceneNode@@PAVFRenderInterface@@VFVector@@KPAUUser@@W4TargetRenderType@@W4L2FontType@@@Z", &ok);
    void* depthBar = Need(engine,
        "?DrawDepthBar@UCanvas@@UAEXPAVFLevelSceneNode@@PAVFRenderInterface@@VFVector@@KKHM_N@Z", &ok);
    void* coordText = Need(engine,
        "?Draw3DCoordText@UCanvas@@UAEXPAVFLevelSceneNode@@PAVFRenderInterface@@VFVector@@KPAGPAVUTexture@@HHW4L2FontType@@H@Z", &ok);
    void* chat = Need(engine,
        "?DrawChat@FDynamicActor@@QAEXPAVFLevelSceneNode@@PAVFRenderInterface@@VFVector@@@Z", &ok);
    void* getFrame = Need(engine,
        "?GetFrame@USkeletalMeshInstance@@UAEXPAVAActor@@PAVFLevelSceneNode@@PAVFVector@@HAAHK@Z", &ok);
    void* drawSection = Need(engine,
        "?DrawSection@USubSkeletalMeshInstance@@UAEXPAVFDynamicActor@@PAVUSkeletalMesh@@PAVFLevelSceneNode@@ABVFMatrix@@PAV?$TList@PAUFProjectorRenderInfo@@@@PAVFRenderInterface@@HHHMW4EActorEffectType@@@Z", &ok);
    static const uint8_t poolStart[] = { 0x55, 0x8b, 0xec, 0x6a, 0xff, 0x68 };
    void* skinPool = (uint8_t*)engine + SKINPOOL_RVA;
    if (memcmp(skinPool, poolStart, sizeof(poolStart))) { Log("skin pool function not found"); skinPool = NULL; }
    pNodeInit  = (ActorNodeFn)Need(engine,
        "??0FActorSceneNode@@QAE@PAVUViewport@@PAVFRenderTarget@@PAVAActor@@2VFVector@@VFRotator@@M@Z", &ok);
    pNodeFree  = (VoidFn)Need(engine, "??1FActorSceneNode@@UAE@XZ", &ok);
    pUtilFlush = (VoidFn)Need(engine, "?Flush@FCanvasUtil@@QAEXXZ", &ok);
    pSkelMeshClass = Need(engine, "?PrivateStaticClass@USkeletalMesh@@0VUClass@@A", &ok);
    pTexClass  = (StaticClassFn)Need(engine, "?StaticClass@UTexture@@SAPAVUClass@@XZ", &ok);
    pTexInit   = (TexInitFn)Need(engine, "?Init@UTexture@@UAEXHH@Z", &ok);
    pIsA       = (IsAFn)Need(core, "?IsA@UObject@@QBEHPAVUClass@@@Z", &ok);
    pTransient = (TransientFn)Need(core, "?GetTransientPackage@UObject@@SAPAVUPackage@@XZ", &ok);
    pConstruct = (ConstructFn)Need(core,
        "?StaticConstructObject@UObject@@SAPAV1@PAVUClass@@PAV1@VFName@@K1PAVFOutputDevice@@1@Z", &ok);
    pParseParms = (ParseParmsFn)Need(core, "?ParseParms@UObject@@QAEXPBG@Z", &ok);
    pAddToRoot = (VoidFn)Need(core, "?AddToRoot@UObject@@QAEXXZ", &ok);
    pRemoveFromRoot = (VoidFn)GetProcAddress(core, "?RemoveFromRoot@UObject@@QAEXXZ");   // old textures
    pGetUser   = (GetUserFn)GetProcAddress(engine, "?GetUser@UNetworkHandler@@UAEPAUUser@@H@Z");   // level
    pLightCtor = (LightCtorFn)GetProcAddress(engine, "??0FDynamicLight@@QAE@PAVALight@@@Z");        // light
    pLightClass = GetProcAddress(engine, "?PrivateStaticClass@ALight@@0VUClass@@A");
    void* actorRender = Need(engine,
        "?Render@FDynamicActor@@QAEXPAVFLevelSceneNode@@PAV?$TList@PAVFDynamicLight@@@@PAV?$TList@PAUFProjectorRenderInfo@@@@PAVFRenderInterface@@@Z", &ok);
    pGError    = (void**)Need(core, "?GError@@3PAVFOutputDeviceError@@A", &ok);
    pNameInit  = (NameInitFn)Need(core, "??0FName@@QAE@PBGW4EFindName@@@Z", &ok);
    pMatchBone = (MatchBoneFn)Need(engine, "?MatchRefBone@USubSkeletalMeshInstance@@QAEHVFName@@@Z", &ok);
    pNameStr   = (NameStrFn)GetProcAddress(core, "??DFName@@QBEPBGXZ");               // animation names
    if (!ok) return 0;

    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) { Log("MinHook failed"); return 0; }

    // The name hooks first: the portrait is never drawn without them.
    if (!Hook(targetName, (void*)HkTargetName, (void**)&pOrigTargetName, "UCanvas::DrawTargetName")
        || !Hook(optionName, (void*)HkOptionName, (void**)&pOrigOptionName, "UCanvas::DrawTargetOptionName")
        || !Hook(depthBar, (void*)HkDepthBar, (void**)&pOrigDepthBar, "UCanvas::DrawDepthBar")
        || !Hook(coordText, (void*)HkCoordText, (void**)&pOrigCoordText, "UCanvas::Draw3DCoordText")
        || !Hook(chat, (void*)HkChat, (void**)&pOrigChat, "FDynamicActor::DrawChat")
        || !Hook(getFrame, (void*)HkGetFrame, (void**)&pOrigGetFrame, "USkeletalMeshInstance::GetFrame")
        || !Hook(drawSection, (void*)HkDrawSection, (void**)&pOrigDrawSection, "USubSkeletalMeshInstance::DrawSection")
        || (skinPool && !Hook(skinPool, (void*)HkSkinPool, (void**)&pOrigSkinPool, "skin pool"))
        || !Hook(actorRender, (void*)HkActorRender, (void**)&pOrigActorRender, "FDynamicActor::Render")
        || !Hook(postRender, (void*)HkPostRender, (void**)&pOrigPostRender, "UInteractionMaster::MasterProcessPostRender"))
        return 0;

    Log("ready");
    return 0;
}

// Imported by l2.exe only so that the DLL gets loaded with the game.
__declspec(dllexport) void PlayerFace(void)
{
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hinst);
        InitializeCriticalSection(&g_logLock);
        GetModuleFileNameA(hinst, g_dir, MAX_PATH);
        char* slash = strrchr(g_dir, '\\');
        if (slash) slash[1] = 0;
        snprintf(g_ini, sizeof(g_ini), "%sPlayerFace.ini", g_dir);
        LoadConfig();
        if (!IniInt("Enabled", 1)) { Log("disabled in PlayerFace.ini"); return TRUE; }
        CreateThread(NULL, 0, InitThread, NULL, 0, NULL);
    }
    return TRUE;
}
