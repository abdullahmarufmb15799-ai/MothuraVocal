#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/vstgui.h"
#include "editor.h"
#include "params.h"
#include "presets.h"
#include <cstdio>
#include <map>

using namespace VSTGUI;
using namespace Steinberg;

namespace {
constexpr int kW = 900, kH = 560;
const CColor kBg(24, 20, 28), kPanel(39, 33, 45), kText(238, 230, 218),
             kDim(160, 148, 160), kAccent(232, 160, 64), kTrack(70, 60, 78);
constexpr int32_t kPresetTag = 1000;

class Meter : public CView {
public:
    Meter(const CRect& r, bool reduction) : CView(r), isReduction(reduction) {}
    void set(double v) { if (v != value) { value = v; invalid(); } }
    void draw(CDrawContext* c) override {
        CRect r = getViewSize();
        c->setFillColor(kTrack); c->drawRect(r, kDrawFilled);
        CRect f = r;
        f.right = f.left + r.getWidth() * value;
        c->setFillColor(isReduction ? kAccent : CColor(110, 200, 140));
        c->drawRect(f, kDrawFilled);
        setDirty(false);
    }
private:
    bool isReduction; double value = 0;
};

class Editor : public Vst::VSTGUIEditor, public IControlListener {
public:
    explicit Editor(Vst::SingleComponentEffect* e) : Vst::VSTGUIEditor(e), fx(e) {
        ViewRect r(0, 0, kW, kH); setRect(r);
    }
    bool PLUGIN_API open(void* parent, const PlatformType& type) override {
        frame = new CFrame(CRect(0, 0, kW, kH), this);
        frame->setBackgroundColor(kBg);
        label(CRect(20, 12, 400, 42), "MOTHURA VOCAL", kNormalFontVeryBig, kAccent, kLeftText);

        int i = 0;
        for (auto& p : presets()) {
            CRect b(330 + i * 92, 14, 330 + i * 92 + 86, 40);
            auto* btn = new CTextButton(b, this, kPresetTag + i, p.name);
            btn->setTextColor(kText); btn->setFrameColor(kTrack);
            btn->setGradient(nullptr);
            frame->addView(btn);
            ++i;
        }

        panel(10, 55, 430, 135, "CLEAN",    {kInput, kHpf, kGate, kMud, kMudFreq});
        panel(450, 55, 440, 135, "TAME",    {kHarsh, kDeess, kDeessFreq});
        panel(10, 200, 430, 135, "DYNAMICS",{kCompThresh, kCompRatio, kLeveler, kMakeup});
        panel(450, 200, 440, 135, "TONE",   {kWarmth, kBody, kPresence, kAir});
        panel(10, 345, 350, 135, "SPACE",   {kDouble, kDelayMix, kDelayTime, kDelayFb});
        panel(370, 345, 290, 135, "REVERB", {kRevMix, kRevDecay, kRevPre, kRevTone});
        panel(670, 345, 220, 135, "MASTER", {kLoud, kCeiling, kOutput});

        const char* names[] = {"Compression", "Limiter", "Output"};
        for (int m = 0; m < 3; ++m) {
            double x = 20 + m * 270;
            label(CRect(x, 495, x + 110, 511), names[m], kNormalFontSmall, kDim, kLeftText);
            meters[m] = new Meter(CRect(x, 515, x + 240, 525), m < 2);
            frame->addView(meters[m]);
        }
        auto* byp = new CTextButton(CRect(820, 505, 880, 535), this, kBypass, "Bypass", CTextButton::kOnOffStyle);
        byp->setTextColor(kText); byp->setFrameColor(kTrack); byp->setGradient(nullptr);
        byp->setGradientHighlighted(nullptr); byp->setTextColorHighlighted(kAccent);
        byp->setFrameColorHighlighted(kAccent);
        frame->addView(byp);
        controls[kBypass] = byp;

        refresh();
        if (!frame->open(parent, type)) return false;
        timer = makeOwned<CVSTGUITimer>([this](CVSTGUITimer*) { refresh(); }, 33);
        return true;
    }
    void PLUGIN_API close() override {
        timer = nullptr; controls.clear(); values.clear();
        if (frame) { frame->forget(); frame = nullptr; }
    }
    void valueChanged(CControl* c) override {
        int tag = c->getTag();
        if (tag >= kPresetTag) {
            if (c->getValueNormalized() > 0.5f) apply(tag - kPresetTag);
            return;
        }
        double v = c->getValueNormalized();
        fx->setParamNormalized(tag, v);
        fx->performEdit(tag, v);
        showValue(tag, v);
    }
    void controlBeginEdit(CControl* c) override { if (c->getTag() < kNumParams) fx->beginEdit(c->getTag()); }
    void controlEndEdit(CControl* c) override { if (c->getTag() < kNumParams) fx->endEdit(c->getTag()); }

private:
    void apply(int index) {
        std::map<int, double> v;
        for (int i = 0; i < kBypass; ++i) v[i] = kInfo[i].def;
        for (auto& o : presets()[index].values) v[o.first] = o.second;
        v.erase(kInput); // keep the user's gain staging
        for (auto& kv : v) {
            double n = toNorm(kv.first, kv.second);
            fx->beginEdit(kv.first);
            fx->setParamNormalized(kv.first, n);
            fx->performEdit(kv.first, n);
            fx->endEdit(kv.first);
        }
        refresh();
    }
    void refresh() {
        for (auto& kv : controls) {
            auto* c = kv.second;
            if (c->isEditing()) continue;
            float n = (float)fx->getParamNormalized(kv.first);
            if (c->getValueNormalized() != n) { c->setValueNormalized(n); c->invalid(); }
            showValue(kv.first, n);
        }
        for (int m = 0; m < 3; ++m)
            if (meters[m]) meters[m]->set(fx->getParamNormalized(kMeterComp + m));
    }
    void showValue(int id, double n) {
        auto it = values.find(id);
        if (it == values.end()) return;
        double v = toPlain(id, n);
        char t[48];
        if (id == kGate && v < -79.5) std::snprintf(t, sizeof t, "Off");
        else std::snprintf(t, sizeof t, std::fabs(v) >= 100 ? "%.0f %s" : "%.1f %s", v, kInfo[id].unit);
        it->second->setText(t);
    }
    CTextLabel* label(const CRect& r, const char* text, CFontRef font, CColor color, CHoriTxtAlign align) {
        auto* l = new CTextLabel(r, text);
        l->setFont(font); l->setFontColor(color); l->setHoriAlign(align);
        l->setTransparency(true);
        frame->addView(l);
        return l;
    }
    void panel(int x, int y, int w, int h, const char* title, std::initializer_list<int> ids) {
        auto* box = new CViewContainer(CRect(x, y, x + w, y + h));
        box->setBackgroundColor(kPanel);
        frame->addView(box);
        label(CRect(x + 10, y + 6, x + w - 10, y + 24), title, kNormalFontSmall, kAccent, kLeftText);
        double cell = (double)w / ids.size();
        int i = 0;
        for (int id : ids) {
            double cx = x + cell * i + cell / 2;
            label(CRect(cx - cell / 2, y + 28, cx + cell / 2, y + 44), kInfo[id].name, kNormalFontSmall, kText, kCenterText);
            auto* k = new CKnob(CRect(cx - 27, y + 48, cx + 27, y + 102), this, id, nullptr, nullptr,
                                CPoint(0, 0),
                                CKnob::kCoronaDrawing | CKnob::kCoronaOutline | CKnob::kHandleCircleDrawing);
            k->setCoronaColor(kAccent);
            k->setColorShadowHandle(kTrack);
            k->setColorHandle(kText);
            k->setHandleLineWidth(4);
            k->setCoronaInset(2);
            k->setDefaultValue((float)toNorm(id, kInfo[id].def));
            frame->addView(k);
            controls[id] = k;
            values[id] = label(CRect(cx - cell / 2, y + 108, cx + cell / 2, y + 126), "", kNormalFontSmall, kDim, kCenterText);
            ++i;
        }
    }

    Vst::SingleComponentEffect* fx;
    std::map<int, CControl*> controls;
    std::map<int, CTextLabel*> values;
    Meter* meters[3] = {};
    SharedPointer<CVSTGUITimer> timer;
};
} // namespace

IPlugView* createEditor(Vst::SingleComponentEffect* effect) { return new Editor(effect); }
