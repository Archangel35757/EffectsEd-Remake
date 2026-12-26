// Kleine Helfer, die mehrere Teile der Oberflaeche brauchen.
//
// Beim Aufteilen von app.cpp stellte sich heraus, dass zwei Funktionen aus
// dem anonymen Namensraum von mehreren Stellen gebraucht wurden. In einer
// 3500-Zeilen-Datei faellt so etwas nicht auf — sobald die Datei geteilt ist,
// muss man sich entscheiden, wohin sie gehoeren.
//
// Genau das ist der Gewinn: die Aufteilung macht sichtbar, was gemeinsam
// benutzt wird.
#pragma once

#include <cmath>
#include <algorithm>
#include <type_traits>

#include "efx/theme.h"
#include "efx/effect.h"
#include "efx/layout.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "theme_imgui.h"
#include "testmarke.h"

namespace efx::gui {
namespace shared {

inline constexpr int kSpinReset = 1000000;
// Die beiden Pfeile rechts neben einem Feld. Gibt die Zahl der Schritte
// zurueck (negativ nach unten, 0 ohne Klick, beim Halten beschleunigt).
inline int spinner(const char* mark) {
    const float h = ImGui::GetFrameHeight();
    const float w = std::round(h * 0.6f);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float half = std::floor(h * 0.5f);
    int direction = 0;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    for (int k = 0; k < 2; ++k) {
        const ImVec2 pos(at.x, at.y + (k == 0 ? 0.0f : half));
        const ImVec2 size(w, k == 0 ? half : h - half);
        ImGui::SetCursorScreenPos(pos);
        ImGui::PushID(k);
        if (ImGui::InvisibleButton("##spin", size)) {
            // Beschleunigung wie die Up-Down-Felder des Originals (UDM_SETACCEL,
            // gemessen: 0 s -> 1 Schritt, 2 s -> 5, 5 s -> 20 beim Halten).
            const float held = ImGui::GetIO().MouseDownDuration[ImGuiMouseButton_Left];
            const int accel = held >= 5.0f ? 20 : (held >= 2.0f ? 5 : 1);
            direction = (k == 0 ? 1 : -1) * accel;
        }
        const std::string name = std::string(mark) + (k == 0 ? "+" : "-");
        testmarke::marke(name.c_str());
        const bool hot = ImGui::IsItemHovered();
        if(k==1 && hot && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) direction=kSpinReset;
        const bool held = ImGui::IsItemActive();
        draw->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y),
                            ImGui::GetColorU32(held  ? ImGuiCol_FrameBgActive
                                               : hot ? ImGuiCol_FrameBgHovered
                                                     : ImGuiCol_FrameBg));
        // Ein kleines Dreieck, nach oben bzw. unten.
        const float cx = pos.x + size.x * 0.5f;
        const float cy = pos.y + size.y * 0.5f;
        const float r = std::max(2.0f, std::min(size.x, size.y) * 0.28f);
        const ImU32 ink = ImGui::GetColorU32(ImGuiCol_Text);
        if (k == 0) {
            draw->AddTriangleFilled(ImVec2(cx - r, cy + r * 0.5f), ImVec2(cx + r, cy + r * 0.5f),
                                    ImVec2(cx, cy - r * 0.6f), ink);
        } else {
            draw->AddTriangleFilled(ImVec2(cx - r, cy - r * 0.5f), ImVec2(cx, cy + r * 0.6f),
                                    ImVec2(cx + r, cy - r * 0.5f), ink);
        }
        ImGui::PopID();
    }
    ImGui::PopItemFlag();
    // Den Platz als ein Element belegen, damit die Zeile weiterlaeuft.
    ImGui::SetCursorScreenPos(at);
    ImGui::Dummy(ImVec2(w, h));
    return direction;
}

inline float spinnerWidth() { return std::round(ImGui::GetFrameHeight() * 0.6f); }

// A native tab strip with a framed, padded content region. Nested sheets use
// their own group extents; the selected native tab joins the common page.
inline bool beginSheetBar(const char* id) {
    const auto flags=ImGui::GetCurrentWindow()->Flags;
    const ImGuiCol bg=(flags&ImGuiWindowFlags_ChildWindow)?ImGuiCol_ChildBg:
        (flags&ImGuiWindowFlags_Popup)?ImGuiCol_PopupBg:ImGuiCol_WindowBg;
    ImGui::PushStyleColor(ImGuiCol_TabSelected,ImGui::GetStyleColorVec4(bg));
    ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected,ImGui::GetStyleColorVec4(bg));
    if(ImGui::BeginTabBar(id))return true;
    ImGui::PopStyleColor(2);return false;
}
inline void endSheetBar(){ImGui::EndTabBar();ImGui::PopStyleColor(2);}
inline void beginSheetPage() {
    ImGui::BeginGroup();
    ImGui::Indent(6.0f);
    ImGui::Dummy(ImVec2(0,2));
}
inline void endSheetPage() {
    ImGui::Dummy(ImVec2(0,2));
    ImGui::Unindent(6.0f);
    ImGui::EndGroup();
    const auto a=ImGui::GetItemRectMin(), b=ImGui::GetItemRectMax();
    const float right=std::max(b.x, a.x+ImGui::GetContentRegionAvail().x);
    auto* dl=ImGui::GetWindowDrawList();
    const auto edge=ImGui::GetColorU32(ImGuiCol_Border);
    dl->AddLine({a.x,a.y-3},{a.x,b.y},edge);
    dl->AddLine({a.x,b.y},{right,b.y},edge);
    dl->AddLine({right,b.y},{right,a.y-3},edge);
}
// ColorPicker4 is used with alpha disabled so ImGui can show the initial RGB
// alongside the draft. The three-component API has no reference-color argument.
inline bool colorPicker3WithOriginal(const char* label, float* rgb, const float* original) {
    float rgba[4] = {rgb[0], rgb[1], rgb[2], 1.0f};
    const float ref[4] = {original[0], original[1], original[2], 1.0f};
    const bool changed = ImGui::ColorPicker4(label, rgba,
        ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_DisplayRGB |
        ImGuiColorEditFlags_DisplayHSV | ImGuiColorEditFlags_DisplayHex |
        ImGuiColorEditFlags_Uint8, ref);
    if (changed) for (int i=0;i<3;++i) rgb[i] = rgba[i];
    return changed;
}

// Getippte Zahlen gelten, wenn das Tippen endet — nicht bei jeder Ziffer.
//
// ImGui uebernimmt den Text eines Zahlenfelds bei jedem Tastendruck. Wer in
// "Life" (Min 100, Max 500) im Max-Feld 800 eintippte, hatte nach der ersten
// Ziffer Max = 8; "Min <= Max" zog Min auf 8 herunter, und dort blieb es, als
// aus der 8 eine 800 wurde (Video eines Anwenders, 14.11.2026). Genauso
// stellte die "0" von "0.05" im Feld der Wiederholrate fuer einen Augenblick
// 1 ms ein, und jede Ziffer startete die Vorschau neu.
//
// Jetzt gilt der Wert, wenn das Feld verlassen wird: Enter, Tab, Klick
// daneben — wie im alten EffectsEd, das erst mit Enter oder Apply uebernahm.
// Escape verwirft das Getippte. Ziehen mit der Maus und die Pfeile wirken
// weiter sofort.
struct TypedValue {
    ImGuiID id = 0;
    const void* owner = nullptr;
    int frame = -100;
    double value = 0.0;
    bool valid = false;
};
inline TypedValue& typedValue() {
    static TypedValue value;
    return value;
}
// Wem die Felder gerade gehoeren — auf der Eigenschaftsseite das Segment.
// Die Felder zweier Segmente tragen dieselben ImGui-Kennungen; ein fuer
// Segment A getippter Wert darf nie in Segment B landen.
inline const void*& typedOwner() {
    static const void* owner = nullptr;
    return owner;
}
struct TypedOwnerScope {
    const void* saved;
    explicit TypedOwnerScope(const void* owner) : saved(typedOwner()) { typedOwner() = owner; }
    ~TypedOwnerScope() { typedOwner() = saved; }
    TypedOwnerScope(const TypedOwnerScope&) = delete;
    TypedOwnerScope& operator=(const TypedOwnerScope&) = delete;
};

// Ruft `widget(&wert)` auf (DragFloat, SliderFloat, DragInt ...) und gibt
// true zurueck, sobald *v einen neuen Wert hat: beim Ziehen sofort, beim
// Tippen einmal am Ende.
template <class T, class Widget>
bool commitTyped(const char* label, T* v, Widget&& widget) {
    const ImGuiID id = ImGui::GetID(label);
    TypedValue& t = typedValue();
    if (t.valid && t.id == id && t.owner != typedOwner() && ImGui::TempInputIsActive(id)) {
        // Das Feld zeigt inzwischen ein anderes Segment, waehrend noch fuer
        // das alte getippt wird: die Eingabe beenden und verwerfen, statt sie
        // dem neuen zuzuschreiben.
        ImGui::ClearActiveID();
        t.valid = false;
    }
    const bool mine = t.valid && t.id == id && t.owner == typedOwner();
    const bool typingBefore = ImGui::TempInputIsActive(id);
    T x = (typingBefore && mine) ? static_cast<T>(t.value) : *v;
    const bool changed = widget(&x);
    const bool typingNow = ImGui::TempInputIsActive(id);
    const auto commit = [v](T value) {
        // Unveraendert? (NaN gilt als Aenderung; keepFinite weist es ab.)
        bool same = !(value < *v) && !(value > *v);
        if constexpr (std::is_floating_point_v<T>) same = same && !std::isnan(value);
        if (same) return false;
        *v = value;
        return true;
    };
    if (typingNow) {
        // Es wird (noch) getippt: nur merken.
        if (!(typingBefore && mine)) {
            t.id = id;
            t.owner = typedOwner();
            t.value = static_cast<double>(*v);
            t.valid = true;
        }
        if (changed) t.value = static_cast<double>(x);
        t.frame = ImGui::GetFrameCount();
        return false;
    }
    if (typingBefore) {
        // In diesem Aufruf beendet: Enter, Tab oder Klick daneben.
        t.valid = false;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) return false;
        return commit(changed ? x : (mine ? static_cast<T>(t.value) : *v));
    }
    if (mine) {
        // Beendet, weil ein anderes Element in diesem Bild schon vorher aktiv
        // wurde (Klick auf einen Knopf weiter oben). Nur unmittelbar danach:
        // war das Feld zwischendurch gar nicht zu sehen, gilt nichts.
        t.valid = false;
        if (ImGui::GetFrameCount() - t.frame > 1) return false;
        return commit(static_cast<T>(t.value));
    }
    if (changed) *v = x;
    return changed;
}

// Zahlenfelder, die getipptes "nan" und "inf" abweisen.
//
// ImGui liest den Text eines Feldes mit atof — und das nimmt "nan" und "inf"
// an. Ueber die Eigenschaftsseite landete so "life nan 100" in der Datei, und
// eine unendliche Dauer lief in eine Umwandlung nach int (Fehlersuche
// 03.10.2026). Der alte Wert bleibt dann stehen, und die Grenzen gelten auch
// beim Tippen (lo >= hi heisst wie bei ImGui: keine Grenzen).
inline bool keepFinite(float* v, const float* before, int count, float lo, float hi) {
    bool ok = true;
    for (int i = 0; i < count; ++i) ok = ok && std::isfinite(v[i]);
    if (!ok) {
        for (int i = 0; i < count; ++i) v[i] = before[i];
        return false;
    }
    if (lo < hi) {
        for (int i = 0; i < count; ++i) v[i] = v[i] < lo ? lo : (v[i] > hi ? hi : v[i]);
    }
    return true;
}
inline bool dragFloatFinite(const char* label, float* v, float speed, float lo, float hi,
                            const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    const float before = *v;
    return commitTyped(label, v, [&](float* x) {
               return ImGui::DragFloat(label, x, speed, lo, hi, format, flags);
           }) &&
           keepFinite(v, &before, 1, lo, hi);
}
inline bool dragIntTyped(const char* label, int* v, float speed, int lo, int hi) {
    return commitTyped(label, v, [&](int* x) { return ImGui::DragInt(label, x, speed, lo, hi); });
}
inline bool dragFloat3Finite(const char* label, float* v, float speed, float lo, float hi,
                             const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    const float before[3] = {v[0], v[1], v[2]};
    return ImGui::DragFloat3(label, v, speed, lo, hi, format, flags) && keepFinite(v, before, 3, lo, hi);
}
// Right-click snaps to the nearest coarse step; dragging retains the
// slider's original linear/logarithmic mapping. Wheel uses a fine step.
struct SliderGesture {
    ImGuiID id = 0;
    float start = 0;
    ImVec2 mouse{};
    const void* owner=nullptr;
    int lastFrame=-1;
};
inline SliderGesture& sliderGesture() { static SliderGesture state; return state; }
inline bool sliderMouse(const char* label,float* v,float lo,float hi,bool vertical,
                        ImGuiSliderFlags flags,float fine,float coarse) {
    const ImGuiID id=ImGui::GetID(label);
    auto& state=sliderGesture();
    const bool hovered=ImGui::IsItemHovered();
    const auto& io=ImGui::GetIO();
    const int frame=ImGui::GetFrameCount();
    if(state.id==id&&(state.owner!=typedOwner()||state.lastFrame<frame-1))state.id=0;
    if (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) {
        if(state.id==id)state.id=0;
        return false;
    }
    if(ImGui::TempInputIsActive(id))return false;
    if(hovered&&!ImGui::IsAnyItemActive())ImGui::SetKeyOwner(ImGuiKey_MouseWheelY,id);
    if(hovered && !ImGui::IsAnyItemActive() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        state.id=id;state.start=*v;state.mouse=io.MousePos;
        state.owner=typedOwner();state.lastFrame=frame;
        ImGui::SetKeyOwner(ImGuiKey_MouseRight,id);
    }
    float candidate=*v;
    bool adjusted=false;
    if(state.id==id) {
        state.lastFrame=frame;
        if(ImGui::IsMouseDown(ImGuiMouseButton_Right)||ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
            const auto size=ImGui::GetItemRectSize();
            const float movement=vertical?state.mouse.y-io.MousePos.y:io.MousePos.x-state.mouse.x;
            float raw=state.start;
            if(std::fabs(movement)>=2.0f) {
                const float ratio=movement/std::max(1.0f,vertical?size.y:size.x);
                if((flags&ImGuiSliderFlags_Logarithmic)&&lo>0&&hi>lo)
                    raw=state.start*std::pow(hi/lo,ratio);
                else raw=state.start+ratio*(hi-lo);
            }
            candidate=std::round(raw/coarse)*coarse;
            adjusted=true;
        }
        if(!ImGui::IsMouseDown(ImGuiMouseButton_Right))state.id=0;
    } else if(hovered && io.MouseWheel!=0 && !ImGui::IsAnyItemActive()) {
        ImGui::SetKeyOwner(ImGuiKey_MouseWheelY,id);
        candidate=std::round((*v+io.MouseWheel*fine)/fine)*fine;
        adjusted=true;
    }
    if(!adjusted)return false;
    candidate=std::clamp(candidate,lo,hi);
    if(!std::isfinite(candidate)||candidate==*v)return false;
    *v=candidate;
    if(GImGui->ActiveId==0||GImGui->ActiveId==id)ImGui::MarkItemEdited(id);
    return true;
}
inline bool sliderFloatFinite(const char* label, float* v, float lo, float hi,
                              const char* format = "%.3f", ImGuiSliderFlags flags = 0,
                              float fine=0.01f,float coarse=1.0f) {
    const float before = *v;
    const ImGuiID id=ImGui::GetID(label);
    bool changed=commitTyped(label, v, [&](float* x) {
        const bool input=ImGui::TempInputIsActive(id) || ImGui::GetIO().KeyCtrl;
        return ImGui::SliderFloat(label,x,lo,hi,(*format||!input)?format:"%.3f",flags);
    });
    changed|=sliderMouse(label,v,lo,hi,false,flags,fine,coarse);
    return changed&&keepFinite(v,&before,1,lo,hi);
}
inline bool vSliderFloatFinite(const char* label, const ImVec2& size, float* v, float lo, float hi,
                               const char* format = "%.3f", ImGuiSliderFlags flags = 0,
                               float fine=0.1f,float coarse=1.0f) {
    const float before=*v;
    const ImGuiID id=ImGui::GetID(label);
    bool changed=commitTyped(label,v,[&](float* x){
        const bool typing=ImGui::TempInputIsActive(id);
        const ImVec2 pos=ImGui::GetCursorScreenPos();
        const ImRect bb(pos,ImVec2(pos.x+size.x,pos.y+size.y));
        if(typing) {
            ImGui::ItemSize(size);
            ImGui::ItemAdd(bb,id);
            return ImGui::TempInputScalar(bb,id,label,ImGuiDataType_Float,x,format,&lo,&hi);
        }
        const float original=*x;
        const bool slide=ImGui::VSliderFloat(label,size,x,lo,hi,"",flags);
        if(ImGui::IsItemHovered() && ImGui::GetIO().KeyCtrl &&
           ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            *x=original;
            return ImGui::TempInputScalar(bb,id,label,ImGuiDataType_Float,x,format,&lo,&hi);
        }
        char value[64];
        ImFormatString(value,sizeof(value),format,*x);
        const ImVec2 ts=ImGui::CalcTextSize(value);
        ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x+(size.x-ts.x)*0.5f,pos.y+ImGui::GetStyle().FramePadding.y),
            ImGui::GetColorU32(ImGuiCol_Text),value);
        return slide;
    });
    if(!ImGui::TempInputIsActive(id))
        changed|=sliderMouse(label,v,lo,hi,true,flags,fine,coarse);
    return changed&&keepFinite(v,&before,1,lo,hi);
}

inline const theme::Theme& activeTheme(const layout::Settings& settings) {
    const theme::Theme* found = theme::findTheme(settings.themeId);
    return found ? *found : theme::builtinThemes().front();
}

inline ImVec4 severityColor(Severity severity, const theme::Palette& p) {
    switch (severity) {
        case Severity::Error: return toImGui(p.error);
        case Severity::Warning: return toImGui(p.warning);
        default: return toImGui(p.info);
    }
}

}  // namespace shared

using shared::activeTheme;
using shared::severityColor;

}  // namespace efx::gui
