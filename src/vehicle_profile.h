
#pragma once

#include <cstdint>
#include <cstddef>
#include <array>
#include "effect_transition_engine.h"
#include <vector>
#include <string>

namespace VLS {

// Zona pemasangan LED
enum class LedZone : uint8_t {
    Windshield,
    ExteriorBody,
    Headlight,
    Taillight,
    Interior,
    FrontUpWindshield,
    Roof
};

// Jenis efek LED.
// Urutan enum lama WAJIB dipertahankan untuk kompatibilitas JSON.
enum class LedEffectType : uint8_t {
    RunningLED,
    RunningText,
    RGB,
    StroboWave,
    StroboEyes,
    CustomAnimation
};

// Arah gerakan masing-masing LED/piksel.
enum class LedColorMode : uint8_t {
    Solid,
    Gradient,
    Rainbow,
    ThreeColorGradient,
    ColorCycle,
    ColorWave,
    ColorPulse,
    Alternating
};

enum class LedColorDirection : uint8_t {
    LeftToRight,
    RightToLeft,
    TopToBottom,
    BottomToTop,
    DiagonalDown,
    DiagonalUp,
    CenterOut,
    EdgeToCenter,
    // Appended native RGB directions; existing profile IDs remain unchanged.
    RotateClockwise,
    RotateCounterClockwise,
    FrontToBack,
    BackToFront
};

enum class LedLayerBlendMode : uint8_t {
    Alpha,
    Additive
};

// Dedicated eyebrow animation styles; independent from gaze and blink.
enum class EyebrowMotion : uint8_t {
    Off = 0, Wiper, Synchronized, Alternating, Opposite, Wave, TiltPulse, Expressive
};

// Dedicated Strobo Eyes controls. These are intentionally independent
// from the general-purpose LED motion pattern engine.
enum class EyeShape : uint8_t {
    Original,
    Round,
    Sleepy,
    Angry,
    HalfCircle
};

// Gaze motion is independent from the eye silhouette and blink timing.
// Expression presets and decorative iris motifs are intentionally excluded.
enum class EyeMotion : uint8_t {
    Idle,
    LookLeft,
    LookRight,
    LookUp,
    LookDown,
    LookUpLeft,
    LookUpRight,
    LookDownLeft,
    LookDownRight,
    Scan,
    Shake,
    Wink
};

// Motion is independent from color style and effect family.
enum class LedMotionPattern : uint8_t {
    LeftToRight,
    RightToLeft,
    CenterOut,
    EdgeToCenter,
    ZoomIn,
    ZoomOut,
    FadeIn,
    FadeOut,
    Rolling,
    Flow,
    Wave,
    Diagonal,
    Ripple,
    Pulse,
    AlternateRows,
    AlternateColumns,
    Checkerboard,
    Windmill,
    Spiral,
    Starburst,
    LaserWrite,
    LaserWeld,
    ArrowLeft,
    ArrowRight,
    ArrowUp,
    ArrowDown,
    OpposingArrows,
    CenterCollision,
    CenterBurst,
    DiagonalCollision,
    DiagonalCenterBurst,
    MultiCollision,
    CrossBurst,
    RadialBurst,
    PingPong,
    MirrorReflection,
    ReflectiveWave,
    CollisionRebound,
    CenterSplit,
    DualFlow,
    MirroredDiagonal,
    DoubleRebound,
    VerticalSweep,
    SideCollision,
    CornerBurst,
    TwinSpiral,
    OrbitRing,
    MeteorShower,
    CometChase,
    KnightScanner,
    Heartbeat,
    AuroraFlow,
    PrismPulse,
    FlameFlicker,
    Waterfall,
    Vortex,
    SinglePanelFlutterWave,
    OrbitingBeacons,
    CurvedSweep,
    SquareExpand,
    SquareCollapse,
    CircleExpand,
    CircleCollapse,
    TriangleConverge,
    CometOrbit,
    LadderSweepPulse,
    ChevronCascade,
    LadderSweep,
    MultiAxisCenterBurst,
    TripleMirrorWave,
    SegmentedCenterExpand,
    AccumulateLeftToRight,
    AccumulateRightToLeft,
    AccumulateCenterOut,
    AccumulateEdgesToCenter,
    SideAnchoredCenterSlider,
    CenterAnchoredSideSlider,
    TetrisDrop,
    DnaHelix,
    MorseSignal,
    GlyphMorph,
    PixelShuffle,
    EqualizerBars,
    CellularPulse,

    // Retain historical numeric IDs so saved profiles remain compatible.
    LadderSweepReverse,
    LadderSweepCenterOut,
    LadderSweepCenterIn,
    LadderSweepDoubleRunner,
    GatlingGun,
    LadderSweepDiagonal,
    LadderSweepVertical,
    LadderSweepAlternating,
    MirrorDiagonalCross,
    MirrorDiagonalConverge,
    MirrorDiagonalDiverge,
    SegmentedFlutterWave,
    // Additional mirrored diagonal motion variants.
    MirrorDiagonalReverse,
    MirrorDiagonalDouble,
    MirrorDiagonalDiamond,
    BulletBarrage,
    // New full-canvas patterns reuse the former advanced-motion numeric slots.
    DualCounterRotatingWindmills,
    CenterClashDispersion,
    DoubleSegmentedFlutterWave,
    TripleSegmentedFlutterWave,
    FiveDragonsSequential,
    FiveDragonsTeleport,
    PanelSegmentedFlutterWave,
    PairedPanelSegmentedFlutterWave,
    PairedPanelSegmentedFlutterWaveV2,
    PairedPanelSegmentedFlutterWaveV3,
    PairedPanelSegmentedFlutterWaveV4,
    RetiredAdvancedMotionSlot,
    BoxCrossfire,
    BoxSplitBurst,
    // Appended IDs preserve compatibility with existing saved profiles.
    ChevronDoubleRunner, ChevronTripleRunner,
    ChevronDoubleOpposingPair, ChevronTripleOpposingPair,
    ChevronFadeTrail, ChevronDelayedCascade,
    ChevronTeleportBurst, ChevronSpiralVortex,
    // New dot-based radial patterns; appended to preserve saved profile IDs.
    DotSpiral, TwinDotVortex, DoubleCoreDotVortex,
    // Paired and quad streams with visible dotted tails.
    TwinStreamSerpentine, QuadStreamSerpentine,
    TwinStreamCurvedPull, QuadStreamCurvedPull,
    // Distinct gravitational absorption effect, not a spiral or vortex.
    BlackHole,
    // Three-column dragon motion with opposing vertical lanes and a central orbit.
    DragonOrbitFlutter,
    // Append-only IDs for the six newly selected procedural patterns.
    PinballRicochet, KineticFan, MechanicalIris,
    HolographicDimension, HolographicKaleidoscope, MeteorGalaxy,
    // Appended per-panel flutter variant; do not renumber existing saved patterns.
    PairPanelFlutterWave,
    // Six replacement motion patterns reuse these stable saved-profile IDs.
    // Display names: Ribbon Exchange, Crossing Currents, Tilted Ribbon,
    // Rolling Panel, Parallax Windows, Folded Sweep.
    PrismKaleidoMatrix, MirrorFacetCascade, InfiniteMirrorRecursion,
    KaleidoMirrorFolding, HolographicTessellation, GeometricFractalBloom,
    // Five genuinely new procedural motion patterns appended to preserve all existing IDs.
    TwinCrescentSweep, SpiralFreeMirrorFlip, DiamondChainRelay, ShutterBloom, WaveformBridge,
    // Slide / Scroll / Wipe / Mirror geometric family (append-only IDs).
    WSlide, WScroll, WWipe, WMirror,
    BracketSlide, BracketScroll, BracketWipe, BracketMirror,
    FrameSlide, FrameScroll, FrameWipe, FrameMirror,
    DiamondSlide, DiamondScroll, DiamondWipe, DiamondMirror,
    // Expanding / contracting ripple contours; appended to preserve saved IDs.
    DiamondRipple, WRipple,
    // Directional half-circle ripples appended to preserve existing saved IDs.
    RippleTopHalfCircle, RippleBottomHalfCircle,
    RippleLeftHalfCircle, RippleRightHalfCircle,
    RocketWipe, RocketBounce, RocketChase, RocketConvoy,
    // New Ripple + Matrix Folding replacement family (append-only IDs).
    MultiSourceRipple, RectangularRipple, DiagonalInterference, ParallelRippleTrain,
    CrossRipple, BoundaryReboundRipple, CascadingRippleField,
    AccordionFold, BookFold, DiagonalHingeFold, AlternatingTileFold,
    ZipperFold, PleatedFold,
    // Fresh canvas motion patterns appended to preserve every existing profile ID.
    RibbonSweepTransit, SineCrossingCurrents, PixelStaircaseMarch,
    OrbitBeaconRelay, TwinGatePassage, DiagonalFlipCurrent
};


// Per-panel Strobo Wave motion and density. Fixed-size storage avoids per-frame
// allocations and keeps profiles bounded on low-memory Android devices.
enum class MotionDensityMode : uint8_t {
    Adaptive = 0,
    Fixed = 1,
    Scalable = 2,
    Custom = 3
};

// Defines how different panel motions are composed into one visual field.
enum class PanelMotionCompositionMode : uint8_t {
    UnifiedGeometry = 0,
    CoordinatedMotion = 1,
    IndependentMotion = 2
};

struct StroboWavePanelConfig {
    bool enabled = true;
    // Coordinated mode inherits the main motion pattern unless explicitly overridden.
    bool useCustomMotionPattern = false;
    LedMotionPattern motionPattern = LedMotionPattern::LeftToRight;
    LedColorDirection direction = LedColorDirection::LeftToRight;
    MotionDensityMode densityMode = MotionDensityMode::Adaptive;
    float densityX = 1.0f;
    float densityY = 1.0f;
    float phaseOffset = 0.0f;
    // Per-panel orientation overrides; applied in panel-local matrix space.
    bool mirrorHorizontal = false;
    bool mirrorVertical = false;
};

enum class MotionPlaybackMode : uint8_t {
    Manual,
    Automatic,
    Sequential,
    Random
};

using ColorPlaybackMode = MotionPlaybackMode;

enum class ColorDirectionPlayback : uint8_t { Manual, Automatic, Sequential, Random };

// Spermatozoa Formation has two continuous travel behaviors.
enum class SpermatozoaMotionMode : uint8_t {
    Bounce,
    ExitFlow
};

// Texture-set playback is independent from gaze/blink motion playback.
enum class EyeTexturePlaybackMode : uint8_t {
    Manual,
    Automatic,
    Sequence,
    Random
};

struct EyeTextureDesign {
    std::string name;
    std::string textureName;
    bool mappingConfigured = false;
    float irisCenterX = 0.50f;
    float irisCenterY = 0.50f;
    float irisRadiusX = 0.25f;
    float irisRadiusY = 0.30f;
    float pupilCenterX = 0.50f;
    float pupilCenterY = 0.50f;
    float pupilRadiusX = 0.10f;
    float pupilRadiusY = 0.14f;
};

// Immutable per-frame snapshot shared by strip and matrix renderers.
// Pattern selection and base animation phase are resolved once, not per pixel.
struct MotionFrameState {
    uint32_t timeMs = 0;
    uint32_t intervalMs = 3000;
    uint32_t cycleIndex = 0;
    float phase = 0.0f;
    // Time/speed-derived cycle value shared by every pixel in this effect frame.
    float elapsedCycles = 0.0f;
    LedMotionPattern pattern = LedMotionPattern::LeftToRight;
    LedMotionPattern previousPattern = LedMotionPattern::LeftToRight;
    float transitionProgress = 1.0f;
};

enum class RunningTextMotion : uint8_t {
    ScrollLeft,
    ScrollRight,
    BounceHorizontal,
    ScrollUp,
    ScrollDown,
    BounceVertical,
    Static
};

enum class RunningTextPlaybackMode : uint8_t {
    Manual = 0,
    Automatic = 1,
    Sequence = 2
};

enum class LedDirection : uint8_t {
    LeftToRight,
    RightToLeft,
    TopToBottom,
    BottomToTop,
    CustomAngle
};

// Posisi dan ukuran LED relatif terhadap kendaraan
struct LedTransform {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    float rotationX = 0.0f;
    float rotationY = 0.0f;
    float rotationZ = 0.0f;

    // Lengkungan permukaan LED (offset kedalaman maksimum di tengah, unit kendaraan).
    float curvature = 0.0f;

    // Koreksi arah hadap/POV setelah rotasi pemasangan.
    float facingYaw = 0.0f;
    float facingPitch = 0.0f;

    // Mirror the local LED plane without changing its vehicle-space position.
    bool mirrorHorizontal = false;
    bool mirrorVertical = false;

    float width = 1.0f;
    float height = 1.0f;
    float stretchX = 1.0f;
    float stretchY = 1.0f;
};

enum class LedElementShape : uint8_t {
    Square = 0,
    CircleFilled = 1,
    CircleOutline = 2,
    Diamond = 3,
    Triangle = 4,
    Hexagon = 5,
    Octagon = 6,
    Inherit = 255
};

// Konfigurasi satu LED/piksel matriks.
struct LedMatrixPixel {
    bool enabled = true;

    // Per-pixel shape; Inherit uses the effect-level shape for compatibility.
    LedElementShape elementShape = LedElementShape::Inherit;

    // Arah gerakan LED ini, independen dari LED lainnya.
    LedDirection direction = LedDirection::LeftToRight;

    // Digunakan jika direction = CustomAngle.
    // Satuan derajat.
    float customAngle = 0.0f;

    // Warna individual LED.
    uint8_t red = 255;
    uint8_t green = 255;
    uint8_t blue = 255;

    float brightness = 1.0f;
    float speed = 1.0f;

};

// Konfigurasi sistem LED Matrix.
struct LedMatrixConfig {
    bool enabled = false;

    // Jumlah kolom dan baris matriks.
    uint16_t columns = 12;
    uint16_t rows = 1;

    // Optional shared logical canvas. Multiple physical matrix regions can
    // address one continuous coordinate space by using the same canvas size
    // and different offsets. Disabled by default for backward compatibility.
    bool canvasEnabled = false;
    uint16_t canvasColumns = 12;
    uint16_t canvasRows = 1;
    uint16_t canvasOffsetColumn = 0;
    uint16_t canvasOffsetRow = 0;

    // Setiap elemen mewakili satu LED/piksel.
    // Urutan: kiri ke kanan, kemudian baris berikutnya.
    std::vector<LedMatrixPixel> pixels;
};

// Posisi dan ukuran LED relatif terhadap kendaraan
// (transformasi satu placement).
struct LedEffectConfig {
    LedEffectType type = LedEffectType::RunningLED;

    bool enabled = true;

    // Multi-layer composition: lower order draws first; higher order draws on top.
    uint8_t layerOrder = 0;
    LedLayerBlendMode blendMode = LedLayerBlendMode::Alpha;
    // Physical shape of each LED/pixel; panel bounds remain rectangular.
    LedElementShape elementShape = LedElementShape::Square;

    // Per-effect lighting controls. Disabled by default to keep legacy profiles light.
    bool coronaEnabled = false;
    bool glowEnabled = false;
    bool lightSpreadEnabled = false;
    float coronaIntensity = 0.75f;
    float glowIntensity = 0.55f;
    float lightSpreadIntensity = 0.30f;

    uint8_t red = 255;
    uint8_t green = 255;
    uint8_t blue = 255;

    float brightness = 1.0f;
    float opacity = 1.0f;
    float speed = 1.0f;
    // Dedicated options for Spermatozoa Formation.
    uint8_t spermatozoaLaneCount = 5; // Valid values: 3, 5, 7.
    SpermatozoaMotionMode spermatozoaMode = SpermatozoaMotionMode::Bounce;

    // Dedicated vertical panel stack for Strobo Wave. Panel cells are
    // addressed within one logical canvas; no heap-backed panel list.
    bool stroboPanelStackEnabled = true;
    uint8_t stroboPanelCount = 5;
    uint16_t stroboPanelColumns = 21;
    uint16_t stroboPanelRows = 7;
    uint8_t stroboPanelGapRows = 2;
    PanelMotionCompositionMode stroboCompositionMode =
        PanelMotionCompositionMode::UnifiedGeometry;
    // Optional hard strobe blink; disabled by default so motion remains visually clean.
    bool stroboFlashEnabled = false;
    uint32_t stroboFlashPeriodMs = 500;
    std::array<StroboWavePanelConfig, 7> stroboPanels;

    uint32_t durationMs = 1000; // Per-step duration for this LED's Custom sequence.

    LedColorMode colorMode = LedColorMode::Solid;
    ColorPlaybackMode colorPlayback = ColorPlaybackMode::Manual;
    uint32_t colorIntervalMs = 3000;
    LedMotionPattern motionPattern = LedMotionPattern::LeftToRight;
    MotionPlaybackMode motionPlayback = MotionPlaybackMode::Manual;
    uint32_t motionIntervalMs = 3000;
    uint8_t secondaryRed = 0;
    uint8_t secondaryGreen = 120;
    uint8_t secondaryBlue = 255;
    uint8_t tertiaryRed = 0;
    uint8_t tertiaryGreen = 80;
    uint8_t tertiaryBlue = 255;
    LedColorDirection colorDirection = LedColorDirection::LeftToRight;
    ColorDirectionPlayback colorDirectionPlayback = ColorDirectionPlayback::Manual;
    float colorSpread = 1.0f;

    // Strobo Eyes: three silhouettes, independent gaze motion and palettes.
    EyeShape eyeShape = EyeShape::Original;
    EyeMotion eyeMotion = EyeMotion::Idle;
    MotionPlaybackMode eyeMotionPlayback = MotionPlaybackMode::Manual;
    uint32_t eyeMotionIntervalMs = 3000;
    uint32_t eyeBlinkIntervalMs = 3200;
    // Independent continuous rotation of the iris artwork; pupil remains centered.
    bool eyeIrisRotationEnabled = false;
    bool eyeIrisRotationClockwise = true;
    // When enabled, the right iris rotates opposite to the left iris.
    bool eyeIrisRotationOppositeEyes = false;
    float eyeIrisRotationSpeed = 90.0f; // degrees per second

    // One transparent PNG contains both eyebrows side-by-side.
    bool eyeEyebrowsEnabled = false;
    bool eyeEyebrowAutoMotion = false; // Legacy profile compatibility.
    EyebrowMotion eyeEyebrowMotion = EyebrowMotion::Off;
    float eyeEyebrowSpeed = 1.0f;
    // Size controls apply to visible alpha-trimmed artwork, not transparent PNG margins.
    float eyeEyebrowWidthScale = 1.15f;
    float eyeEyebrowHeightScale = 2.5f;
    // Independent offsets are relative to the parent LED canvas, not eye gaze/eye centers.
    float eyeEyebrowLeftOffsetX = 0.0f;
    float eyeEyebrowRightOffsetX = 0.0f;
    float eyeEyebrowLeftOffsetZ = 0.0f;
    float eyeEyebrowRightOffsetZ = 0.0f;
    float eyeEyebrowLeftRaise = 0.0f;
    float eyeEyebrowRightRaise = 0.0f;
    float eyeEyebrowLeftTilt = 0.0f;
    float eyeEyebrowRightTilt = 0.0f;


    // Multiple authored eye artworks. This controller changes designs only;
    // gaze, blink and other eye motion remain on their own timeline.
    std::vector<EyeTextureDesign> eyeTextures;
    EyeTexturePlaybackMode eyeTexturePlayback = EyeTexturePlaybackMode::Manual;
    bool customEyeTextureEnabled = true; // false uses procedural built-in iris/pupil.
    uint8_t eyeTextureIndex = 0;
    uint32_t eyeTextureIntervalMs = 5000;
    std::vector<uint8_t> eyeTextureSequence;
    uint8_t eyeIrisRed = 20;
    uint8_t eyeIrisGreen = 155;
    uint8_t eyeIrisBlue = 255;
    uint8_t eyePupilRed = 5;
    uint8_t eyePupilGreen = 8;
    uint8_t eyePupilBlue = 18;
    // Closed eyelid fill color; defaults to opaque black.
    uint8_t eyeClosedRed = 0;
    uint8_t eyeClosedGreen = 0;
    uint8_t eyeClosedBlue = 0;

    // Normalized per-eye UV regions used to animate a flattened custom PNG.
    // These values are profile metadata, not additional animation images.
    float eyeTextureIrisCenterX = 0.50f;
    float eyeTextureIrisCenterY = 0.50f;
    float eyeTextureIrisRadiusX = 0.25f;
    float eyeTextureIrisRadiusY = 0.30f;
    float eyeTexturePupilCenterX = 0.50f;
    float eyeTexturePupilCenterY = 0.50f;
    float eyeTexturePupilRadiusX = 0.10f;
    float eyeTexturePupilRadiusY = 0.14f;

    // Dedicated playback controls; these do not affect general LED motion.

    // Teks untuk efek RunningText pada LED Matrix.
    std::string text;
    float textSpacing = 1.0f;
    float textScale = 1.0f;
    RunningTextMotion textMotion = RunningTextMotion::ScrollLeft;
    std::string fontName = "default";
    RunningTextPlaybackMode textPlayback = RunningTextPlaybackMode::Manual;
    uint32_t textSequenceIntervalMs = 4000;
    uint8_t textPlaylistIndex = 0;
    std::vector<std::string> textPlaylist;
    std::string textureName;

    // Konfigurasi matriks untuk efek ini.
    LedMatrixConfig matrix;
    // Skip dim/off matrix cells so the vehicle surface remains visible behind them.
    bool transparentMatrixBackground = false;
};

// Practical factory defaults for a visibly segmented vertical Strobo Wave.
// Users can still override every panel's pattern, direction, density and phase.
inline void InitializeStroboWavePanelDefaults(LedEffectConfig& effect) {
    static const LedColorDirection directions[7] = {
        LedColorDirection::LeftToRight,
        LedColorDirection::RightToLeft,
        LedColorDirection::TopToBottom,
        LedColorDirection::RightToLeft,
        LedColorDirection::LeftToRight,
        LedColorDirection::BottomToTop,
        LedColorDirection::LeftToRight
    };
    static const float phases[7] = {
        0.0f, 0.5f, 0.25f, 0.75f, 0.0f, 0.5f, 0.25f
    };
    for (std::size_t i = 0; i < effect.stroboPanels.size(); ++i) {
        StroboWavePanelConfig& panel = effect.stroboPanels[i];
        panel.enabled = true;
        panel.motionPattern = LedMotionPattern::LeftToRight;
        panel.direction = directions[i];
        panel.densityMode = MotionDensityMode::Adaptive;
        panel.densityX = 1.0f;
        panel.densityY = 1.0f;
        panel.phaseOffset = phases[i];
    }
}

// Satu titik pemasangan LED.
struct LedPlacement {
    uint32_t id = 0;
    bool enabled = true;

    // Animation control is independent for every physical LED placement.
    uint8_t animationMode = 0; // AnimationMode::Manual (kept numeric to avoid header dependency).
    uint32_t animationIntervalMs = 3000;
    uint32_t activeEffectIndex = 0;

    LedZone zone = LedZone::ExteriorBody;

    LedTransform transform;

    std::vector<LedEffectConfig> effects;
};

// Satu langkah dalam Effect Sequence.
struct EffectSequenceStep {
    uint32_t placementId = 0;
    uint32_t effectIndex = 0;

    uint32_t durationMs = 1000;
};

// Rangkaian animasi.
struct EffectSequence {
    bool enabled = false;
    bool loop = true;
    EffectTransitionMode transitionMode = EffectTransitionMode::Crossfade;
    EffectTransitionDirection transitionDirection = EffectTransitionDirection::LeftToRight;

    std::vector<EffectSequenceStep> steps;
};

enum class NativeLightScanMode : uint8_t {
    ModelId = 0,
    TextureName = 1
};

enum class NativeRgbColorMode : uint8_t { Solid = 0, Rainbow = 1 };
struct NativeRgbGroupConfig { bool enabled=false; NativeRgbColorMode colorMode=NativeRgbColorMode::Rainbow; LedColorDirection direction=LedColorDirection::LeftToRight; uint8_t red=255,green=255,blue=255; float speed=1.0f,saturation=0.65f; };
static constexpr size_t NATIVE_RGB_NUMBERED_GROUP_COUNT=7;

// Profil konfigurasi satu model kendaraan.
struct NativeVehicleLightConfig {
    NativeLightScanMode scanMode = NativeLightScanMode::ModelId;
    bool highBeamEnabled = false;
    float highBeamRange = 500.0f;
    float highBeamWidthDegrees = 18.0f;
    float highBeamIntensity = 1.25f;
    bool rgbHeadlightsEnabled = false;
    bool rgbTaillightsEnabled = false;
    bool rgbInteriorEnabled = false;
    bool frontAxisPositive = true;
    float rgbFlowSpeed = 1.0f;
    float rgbFlowIntensity = 1.0f;
    NativeRgbColorMode headColorMode = NativeRgbColorMode::Rainbow;
    NativeRgbColorMode tailColorMode = NativeRgbColorMode::Rainbow;
    NativeRgbColorMode interiorColorMode = NativeRgbColorMode::Rainbow;
    LedColorDirection headDirection = LedColorDirection::LeftToRight;
    LedColorDirection tailDirection = LedColorDirection::LeftToRight;
    LedColorDirection interiorDirection = LedColorDirection::LeftToRight;
    uint8_t headRed = 255, headGreen = 255, headBlue = 255;
    uint8_t tailRed = 255, tailGreen = 255, tailBlue = 255;
    uint8_t interiorRed = 255, interiorGreen = 255, interiorBlue = 255;
    float headSpeed = 1.0f, tailSpeed = 1.0f, interiorSpeed = 1.0f;
    float headSaturation = 0.65f, tailSaturation = 0.65f, interiorSaturation = 0.65f;
    // Per-side visual scaling for dedicated/native RGB surfaces.
    // 1.0 preserves the DFF node's original dimensions.
    float headWidthScale = 1.0f, headHeightScale = 1.0f;
    float tailWidthScale = 1.0f, tailHeightScale = 1.0f;
    // Surface offset moves the complete RGB overlay; it does not resize the DFF node.
    float headSurfaceOffset = 0.0f, tailSurfaceOffset = 0.0f;
    // Native RGB is the base lighting layer; placement layers render above it.
    LedLayerBlendMode blendMode = LedLayerBlendMode::Alpha;
    std::array<NativeRgbGroupConfig,NATIVE_RGB_NUMBERED_GROUP_COUNT> headGroups{};
    std::array<NativeRgbGroupConfig,NATIVE_RGB_NUMBERED_GROUP_COUNT> tailGroups{};
    std::array<NativeRgbGroupConfig,NATIVE_RGB_NUMBERED_GROUP_COUNT> interiorGroups{};
};

struct VehicleProfile {
    int modelId = -1;

    bool enabled = true;
    NativeVehicleLightConfig nativeLights;

    std::vector<LedPlacement> placements;

    std::vector<EffectSequence> sequences;
};

} // namespace VLS
