// Die Dialoge: Spielpfad, Wiedergabe, neues Segment, Ursprung, Farben,
// Wind, Auswahllisten, Sonne, Treiberinfo.
//
// Alle nach demselben Muster gebaut — aufgehen, Werte bearbeiten, mit OK
// oder Abbrechen schliessen. Zusammen an einer Stelle sieht man das Muster;
// verstreut in einer 3500-Zeilen-Datei sieht man es nicht.
//
// Teil der Klasse App aus app.h.
#include "app.h"
#include "update.h"
#include <algorithm>
#include <cctype>

#include "efx/changelog.h"
#include "efx/help.h"
#include "app_shared.h"

#include <cfloat>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include "efx/diag.h"
#include "efx/gamepath.h"
#include "efx/paths.h"
#include "efx/version.h"
#include "efx/i18n.h"

namespace efx::gui {

using i18n::Str;
using i18n::tr;

void App::drawGamePathDialog() {
    if (showGamePathDialog_) {
        ImGui::OpenPopup("###gamepath");
        showGamePathDialog_ = false;
        // Das Feld mit dem eingestellten Pfad fuellen — HIER, nicht an jeder
        // Stelle, die den Dialog oeffnet. Der Knopf auf der Startseite tat es
        // nicht, und OK loeschte dann den Spielpfad.
        std::snprintf(gamePathBuffer_, sizeof(gamePathBuffer_), "%s", settings_.gamePath.c_str());
        // Fuer Abbrechen: Zusatzpfade werden im Dialog direkt bearbeitet.
        extraPathsBackup_ = settings_.extraGamePaths;
    }

    // Dieselbe Falle wie beim Wiedergabefenster: automatische Breite plus
    // Eingabefelder mit Breite -1. Ein langer Pfad macht das Fenster sonst so
    // breit wie der Pfad.
    const float pathDialogWidth = 620.0f;
    ImGui::SetNextWindowSize(ImVec2(pathDialogWidth, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(pathDialogWidth, 0.0f),
                                        ImVec2(pathDialogWidth, FLT_MAX));
    if (!ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogGamePath)) + "###gamepath").c_str(), nullptr,
            ImGuiWindowFlags_NoResize)) {
        return;
    }

    ImGui::TextWrapped("%s", tr(Str::GamePathIntro));
    ImGui::Separator();

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputText("##gamePath", gamePathBuffer_, sizeof(gamePathBuffer_));

    // Sofort prüfen, während getippt wird. Der alte Dialog nahm jeden Pfad
    // wortlos an; dass er falsch war, merkte man erst, wenn Shader fehlten —
    // und dann sucht man den Fehler beim Effekt statt beim Pfad.
    const auto inspection = gamepath::inspect(gamePathBuffer_);
    const theme::Palette& palette = activeTheme(settings_).palette;

    switch (inspection.status) {
        case gamepath::Status::Ok: {
            ImGui::TextColored(toImGui(palette.ok), "%s", tr(Str::GamePathValid));
            ImGui::SameLine();
            ImGui::TextDisabled(tr(Str::DialogAssetCounts),
                                tr(Str::GamePathContents), inspection.pk3Count,
                                inspection.shaderCount, inspection.efxCount);
            break;
        }
        case gamepath::Status::Missing:
            ImGui::TextColored(toImGui(palette.error), "%s",
                               tr(Str::GamePathMissing));
            break;
        case gamepath::Status::NotBaseLike:
            ImGui::TextColored(toImGui(palette.warning), "%s",
                               tr(Str::GamePathNoBase));
            for (const auto& note : inspection.notes) {
                ImGui::TextDisabled("  %s", note.c_str());
            }
            break;
        default:
            ImGui::TextDisabled(" ");
            break;
    }

    // Durchsuchen — dieselbe Dateiauswahl wie beim Oeffnen, nur auf einen
    // Ordner. Wer einen Pfad von Hand tippt, vertippt sich.
    ImGui::SameLine();
    if (ImGui::Button(tr(Str::PathsBrowse)) && folderDialog_) {
        // Einen ORDNER waehlen. Vorher musste man im Dateidialog irgendeine
        // Datei anklicken, damit das Programm den Ordner davon nimmt — das
        // funktioniert, aber niemand kommt von selbst darauf, und in einem
        // base-Ordner voller .pk3-Dateien sieht es aus, als solle man ein
        // Archiv auswaehlen.
        //
        // Gemeint ist immer der Ordner: das Programm liest ALLE .pk3-Dateien
        // darin auf einmal, nicht eine bestimmte.
        const std::string picked = folderDialog_(tr(Str::GamePathIntro),
                                                 gamePathBuffer_);
        if (!picked.empty()) {
            std::snprintf(gamePathBuffer_, sizeof(gamePathBuffer_), "%s",
                          picked.c_str());
        }
    }

    // --- Weitere Ordner ---------------------------------------------------
    ImGui::Separator();
    ImGui::TextDisabled("%s", tr(Str::PathsSearched));
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + pathDialogWidth - 40.0f);
    ImGui::TextDisabled("%s", tr(Str::PathsHint));
    ImGui::PopTextWrapPos();

    // Der aktive Pfad steht immer an erster Stelle und laesst sich nicht
    // verschieben — er ist der, der oben im Feld steht.
    ImGui::BeginDisabled();
    ImGui::Bullet();
    ImGui::SameLine();
    ImGui::TextUnformatted(gamePathBuffer_[0] ? gamePathBuffer_ : "—");
    ImGui::EndDisabled();

    // Eine Tabelle mit fester Knopfspalte.
    //
    // Vorher standen die Knoepfe ueber SameLine(breite - 150) an einer festen
    // Stelle — bei einem langen Pfad lagen sie mitten auf dem Text. Eine
    // Tabelle mit fester Spaltenbreite kann das nicht passieren: der Text
    // bekommt, was uebrig bleibt, und wird abgeschnitten statt ueberdeckt.
    int removeAt = -1, moveAt = 0, moveTo = 0;
    if (!settings_.extraGamePaths.empty() &&
        ImGui::BeginTable("##paths", 2,
                          ImGuiTableFlags_SizingFixedFit |
                          ImGuiTableFlags_NoBordersInBody)) {
        ImGui::TableSetupColumn("##path", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##buttons", ImGuiTableColumnFlags_WidthFixed,
                                96.0f);

        for (size_t i = 0; i < settings_.extraGamePaths.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            const auto state = gamepath::inspect(settings_.extraGamePaths[i]);
            const char* path = settings_.extraGamePaths[i].c_str();
            if (state.status == gamepath::Status::Missing) {
                ImGui::TextColored(toImGui(palette.error), "%s", path);
            } else {
                ImGui::TextUnformatted(path);
            }
            // Der volle Pfad im Hinweis — die Spalte kann ihn abschneiden.
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", path);

            ImGui::TableSetColumnIndex(1);
            if (ImGui::SmallButton("^") && i > 0) {
                moveAt = static_cast<int>(i);
                moveTo = static_cast<int>(i) - 1;
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr(Str::PathsUp));
            ImGui::SameLine();
            if (ImGui::SmallButton("v") &&
                i + 1 < settings_.extraGamePaths.size()) {
                moveAt = static_cast<int>(i);
                moveTo = static_cast<int>(i) + 1;
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr(Str::PathsDown));
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) removeAt = static_cast<int>(i);
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", tr(Str::PathsRemove));
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }

    // Erst NACH der Schleife aendern — sonst laeuft der Zeiger ins Leere.
    if (moveAt != moveTo) {
        std::swap(settings_.extraGamePaths[static_cast<size_t>(moveAt)],
                  settings_.extraGamePaths[static_cast<size_t>(moveTo)]);
    }
    if (removeAt >= 0) {
        settings_.extraGamePaths.erase(settings_.extraGamePaths.begin() + removeAt);
    }

    if (ImGui::Button(tr(Str::PathsAdd)) && folderDialog_) {
        const std::string picked =
            folderDialog_(tr(Str::PathsAdd),
                          settings_.extraGamePaths.empty()
                              ? gamePathBuffer_
                              : settings_.extraGamePaths.back().c_str());
        if (!picked.empty()) {
            settings_.extraGamePaths.push_back(gamepath::normalise(picked));
        }
    }

    ImGui::SameLine();
    if (ImGui::Button(tr(Str::GamePathScanSubfolders)) && folderDialog_) {
        // Einen Ordner waehlen und ALLE Spielordner darunter uebernehmen.
        //
        // Der uebliche Fall: man zeigt auf `GameData` und moechte base, seine
        // Mod und den eigenen Arbeitsordner auf einmal haben.
        //
        // Warum das nicht einfach ein rekursives Durchsuchen ist: die
        // ausgepackten Dateien bekaemen dann Pfade wie `base/gfx/...` statt
        // `gfx/...`, und nichts wuerde mehr aufgeloest. Es muessen die
        // WURZELN gefunden und einzeln durchsucht werden.
        const std::string picked =
            folderDialog_(tr(Str::GamePathScanSubfolders), gamePathBuffer_);
        if (!picked.empty()) {
            const auto roots = assets::discoverRoots(picked);
            int added = 0;
            for (const auto& root : roots) {
                const std::string tidy = gamepath::normalise(root);
                bool known = tidy == gamepath::normalise(gamePathBuffer_);
                for (const auto& seen : settings_.extraGamePaths) {
                    if (seen == tidy) known = true;
                }
                if (known) continue;
                settings_.extraGamePaths.push_back(tidy);
                ++added;
            }
            scanMessage_ = added;
        }
    }
    if (scanMessage_ > 0) {
        ImGui::TextDisabled(tr(Str::GamePathFoundRoots), scanMessage_);
    }

    ImGui::Separator();
    ImGui::TextDisabled("%s", tr(Str::GamePathPresets));
    // Zusaetzlich das, was in der Registrierung steht.
    //
    // Die Ladenfassungen auf CD liegen dort, wohin man sie installiert hat —
    // eine Vorlage mit festem Pfad trifft das nur zufaellig. Der Installer von
    // LucasArts traegt den echten Ordner aber ein, und Steam wie GOG tun das
    // ebenfalls.
    //
    // Best effort: was nicht da ist, wird nicht angezeigt. Lieber ein Knopf
    // weniger als einer, der ins Leere fuehrt.
    for (const auto& found : registryGamePaths()) {
        const bool exists =
            gamepath::inspect(found.second).status != gamepath::Status::Missing;
        if (!exists) continue;
        if (ImGui::Button(found.first.c_str())) {
            std::snprintf(gamePathBuffer_, sizeof(gamePathBuffer_), "%s",
                          found.second.c_str());
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", found.second.c_str());
        ImGui::SameLine();
    }

    for (const auto& preset : gamepath::presets()) {
        // Nur Vorlagen anbieten, deren Ordner es auf diesem Rechner gibt —
        // eine Schaltfläche, die einen toten Pfad einträgt, hilft niemandem.
        const bool exists =
            gamepath::inspect(preset.path).status != gamepath::Status::Missing;
        if (!exists) ImGui::BeginDisabled();
        if (ImGui::Button(preset.label)) {
            std::snprintf(gamePathBuffer_, sizeof(gamePathBuffer_), "%s",
                          preset.path);
        }
        if (!exists) ImGui::EndDisabled();
        // Mit der rechten Maustaste als ZUSAETZLICHEN Ordner. So kommt man
        // mit zwei Klicks zu "Grundspiel plus Mod", ohne Pfade zu tippen.
        if (exists && ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
            settings_.extraGamePaths.push_back(gamepath::normalise(preset.path));
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s\n%s", preset.path, tr(Str::PathsAdd));
        }
    }

    ImGui::Separator();
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) {
        settings_.gamePath = gamepath::normalise(gamePathBuffer_);
        diag::info("game paths: " +
                   std::to_string(settings_.allGamePaths().size()));
        rescanAssets();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(Str::MsgCancel), ImVec2(120, 0))) {
        settings_.extraGamePaths = extraPathsBackup_;
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void App::drawPlaybackDialog() {
    // Aufbau wie "Playback Settings" im Original (Dialog 188): links die drei
    // Gruppen, rechts OK und Abbrechen. Bearbeitet wird ein Entwurf; erst Ok
    // uebernimmt ihn — auch in die Wiederholrate der Werkzeugleiste, wie dort.
    if (showPlaybackDialog_) {
        playbackDraft_ = playback_;
        playbackDraft_.repeatRateSeconds = repeatRateSeconds();
        ImGui::OpenPopup("###playback");
        showPlaybackDialog_ = false;
    }
    const float em = ImGui::GetFontSize();
    if (!ImGui::BeginPopupModal((std::string(tr(Str::DialogPlayback)) + "###playback").c_str(),
                                nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const float column = em * 24.0f;
    const float field = em * 5.0f;
    const float slider = column - field - ImGui::GetStyle().ItemSpacing.x - em;

    // Gruppentitel mit Linie nur ueber die linke Spalte (SeparatorText
    // liefe unter OK/Abbrechen durch).
    const auto groupTitle = [column](const char* text) {
        ImGui::Spacing();
        const ImVec2 start = ImGui::GetCursorScreenPos();
        ImGui::TextDisabled("%s", text);
        const float y = start.y + ImGui::GetTextLineHeight() * 0.5f;
        const float x = start.x + ImGui::CalcTextSize(text).x + ImGui::GetStyle().ItemSpacing.x;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(x, y), ImVec2(start.x + column, y),
                                            ImGui::GetColorU32(ImGuiCol_Separator));
    };
    ImGui::BeginGroup();
    ImGui::PushItemWidth(field);

    // --- Repeat Mode
    groupTitle(tr(Str::PlaybackRepeatMode));
    int mode = static_cast<int>(playbackDraft_.mode);
    ImGui::RadioButton(tr(Str::PlaybackOnce), &mode, 0);
    ImGui::RadioButton(tr(Str::PlaybackUntilStopped), &mode, 1);
    ImGui::RadioButton(tr(Str::PlaybackForSeconds), &mode, 2);
    ImGui::SameLine();
    ImGui::BeginDisabled(mode != 2);
    shared::dragFloatFinite("##repeatFor", &playbackDraft_.repeatForSeconds, 0.1f, 0.0f, 600.0f, "%.1f",
                     ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextUnformatted(tr(Str::PlaybackSeconds));
    playbackDraft_.mode = static_cast<playback::RepeatMode>(mode);

    // "Play once" sperrt beide anderen Gruppen (gemessen am Original).
    const bool repeating = playbackDraft_.mode != playback::RepeatMode::Once;
    ImGui::BeginDisabled(!repeating);

    // --- Repeat Rate
    groupTitle(tr(Str::PlaybackRateGroup));
    ImGui::Checkbox(tr(Str::PlaybackEveryFrame), &playbackDraft_.respawnEveryFrame);
    ImGui::BeginDisabled(playbackDraft_.respawnEveryFrame);
    ImGui::TextUnformatted(tr(Str::PlaybackRate));
    float rate = playbackDraft_.repeatRateSeconds;
    if (shared::dragFloatFinite("##rateField", &rate, 0.005f, playback::Settings::kMinRate,
                         playback::Settings::kMaxRate, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        playbackDraft_.setRate(rate);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(slider);
    // Logarithmisch 0.05 bis 5 s wie die Werkzeugleiste des Originals.
    float rateSlider = std::clamp(playbackDraft_.repeatRateSeconds, 0.05f, 5.0f);
    if (shared::sliderFloatFinite("##rateSlider", &rateSlider, 0.05f, 5.0f, "",
                           ImGuiSliderFlags_Logarithmic,0.005f)) {
        playbackDraft_.setRate(rateSlider);
    }
    ImGui::TextUnformatted(tr(Str::PlaybackFrequency));
    // Frequenz = 1 / Rate, gekoppelt (Regler 0.2 bis 20 je Sekunde).
    float frequency = playbackDraft_.frequency();
    if (shared::dragFloatFinite("##freqField", &frequency, 0.05f, 1.0f / playback::Settings::kMaxRate,
                         1.0f / playback::Settings::kMinRate, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
        playbackDraft_.setFrequency(frequency);
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(slider);
    float frequencySlider = std::clamp(playbackDraft_.frequency(), 0.2f, 20.0f);
    if (shared::sliderFloatFinite("##freqSlider", &frequencySlider, 0.2f, 20.0f, "",
                           ImGuiSliderFlags_Logarithmic,0.1f)) {
        playbackDraft_.setFrequency(frequencySlider);
    }
    ImGui::EndDisabled();
    // Gesamtzahl nur bei "Repeat for": Dauer / Rate (2 s / 0.05 = 40, gemessen).
    if (playbackDraft_.mode == playback::RepeatMode::ForSeconds && !playbackDraft_.respawnEveryFrame &&
        playbackDraft_.repeatRateSeconds > 0.0f) {
        ImGui::Text("%s: %d", tr(Str::PlaybackTotal),
                    static_cast<int>(playbackDraft_.repeatForSeconds / playbackDraft_.repeatRateSeconds));
    } else {
        ImGui::TextDisabled("%s: %s", tr(Str::PlaybackTotal), tr(Str::PlaybackNotApplicable));
    }

    // --- Spawn Point Movement
    groupTitle(tr(Str::PlaybackMoveGroup));
    ImGui::Checkbox(tr(Str::PlaybackAnimate), &playbackDraft_.animateSpawnLocation);
    ImGui::BeginDisabled(!playbackDraft_.animateSpawnLocation);
    ImGui::TextUnformatted(tr(Str::PlaybackVelocity));
    const char* axes[3] = {"X", "Y", "Z"};
    float* velocity[3] = {&playbackDraft_.spawnVelocity.x, &playbackDraft_.spawnVelocity.y,
                          &playbackDraft_.spawnVelocity.z};
    for (int k = 0; k < 3; ++k) {
        ImGui::Indent();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(axes[k]);
        ImGui::SameLine(em * 3.5f);
        ImGui::PushID(k);
        shared::dragFloatFinite("##velocity", velocity[k], 1.0f, -4000.0f, 4000.0f, "%.1f");
        ImGui::PopID();
        ImGui::Unindent();
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr(Str::PlaybackResetAfter));
    ImGui::SameLine();
    shared::dragFloatFinite("##resetAfter", &playbackDraft_.resetLocationAfter, 0.1f, 0.0f, 600.0f, "%.2f",
                     ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine();
    ImGui::TextUnformatted(tr(Str::PlaybackSeconds));
    ImGui::EndDisabled();

    ImGui::EndDisabled();
    ImGui::PopItemWidth();
    ImGui::Dummy(ImVec2(column, 0.0f));
    ImGui::EndGroup();

    // --- rechts: OK / Abbrechen
    ImGui::SameLine();
    ImGui::BeginGroup();
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(em * 6.0f, 0))) {
        playback_ = playbackDraft_;
        // "Repeat for N seconds" endet von selbst: die Uhr haelt am Ende an.
        doc().clock.setEndMode(playback_.mode == playback::RepeatMode::UntilStopped
                                   ? timeline::EndMode::Repeat
                                   : timeline::EndMode::Stop);
        settings_.repeat = repeating;
        // Die Werkzeugleiste folgt (und damit das repeatDelay der Datei) —
        // aber nur, wenn die Rate im Dialog wirklich geaendert wurde. Vorher
        // schrieb schon ein blosses OK "repeatDelay 300" in eine Datei ohne
        // repeatDelay: aus einem einmaligen Effekt wurde im Spiel ein
        // wiederholter, und das Dokument galt als geaendert.
        if (std::fabs(playback_.repeatRateSeconds - repeatRateSeconds()) > 0.0005f) {
            setRepeatRateSeconds(playback_.repeatRateSeconds);
        }
        // Laeuft gerade etwas, gilt das Neue sofort.
        if (playing()) previewDirty_ = true;
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::Button(tr(Str::MsgCancel), ImVec2(em * 6.0f, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndGroup();
    ImGui::EndPopup();
}

void App::drawNewSegmentDialog() {
    if (showNewSegmentDialog_) {
        ImGui::OpenPopup("###newsegment");
        showNewSegmentDialog_ = false;
    }
    if (!ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogNewSegment)) + "###newsegment").c_str(),
            nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    // Dieselben dreizehn Typen wie im Original, alphabetisch wie dort.
    static const PrimitiveType kTypes[] = {
        PrimitiveType::CameraShake, PrimitiveType::Cylinder, PrimitiveType::Decal,
        PrimitiveType::Electricity, PrimitiveType::Emitter,
        PrimitiveType::ScreenFlash, PrimitiveType::FxRunner, PrimitiveType::Light,
        PrimitiveType::Line, PrimitiveType::OrientedParticle,
        PrimitiveType::Particle, PrimitiveType::Sound, PrimitiveType::Tail,
    };
    constexpr int kCount = static_cast<int>(sizeof(kTypes) / sizeof(kTypes[0]));
    if (newSegmentType_ < 0 || newSegmentType_ >= kCount) newSegmentType_ = 0;

    ImGui::TextUnformatted(tr(Str::NewSegmentType));
    // So hoch, dass alle dreizehn Typen ohne Rollen passen. Fest 280 Punkte
    // schnitten bei 150 % Skalierung die letzten fuenf ab — der Selbsttest
    // fand "OrientedParticle", "Particle", "Sound" und "Tail" nicht.
    const float listHeight = ImGui::GetTextLineHeightWithSpacing() * (kCount + 0.5f) +
                             ImGui::GetStyle().WindowPadding.y * 2.0f;
    ImGui::BeginChild("typelist", ImVec2(ImGui::GetFontSize() * 16.0f, listHeight),
                      ImGuiChildFlags_Borders);
    for (int i = 0; i < kCount; ++i) {
        if (ImGui::Selectable(typeName(kTypes[i]), newSegmentType_ == i)) {
            newSegmentType_ = i;
        }
        // Doppelklick uebernimmt sofort — im Original genauso.
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
            // Doppelklick = Ok. Vorher legte der Doppelklick ein Primitive{}
            // mit anderen Vorgaben an als Ok (freshPrimitive) und trug den
            // Rueckgaengig-Schritt ein, BEVOR der Typ gesetzt war.
            newSegmentType_ = i;
            cmdAddSegment(kTypes[i]);
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginGroup();
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) {
        // Mit brauchbaren Anfangswerten: ein neues CameraShake ohne Staerke
        // und Reichweite tut gar nichts, und das sieht aus wie ein Fehler im
        // Programm.
        cmdAddSegment(kTypes[newSegmentType_]);
        ImGui::CloseCurrentPopup();
    }
    if (ImGui::Button(tr(Str::MsgCancel), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::Spacing();
    // Die Beschreibung des gewaehlten Typs — im Original steht sie rechts
    // neben der Liste, und sie ist das einzige, was einem beim Auswaehlen
    // hilft.
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + 200.0f);
    ImGui::TextUnformatted(typeDescription(kTypes[newSegmentType_]));
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();

    ImGui::EndPopup();
}

void App::drawSpawnOriginDialog() {
    if (showSpawnOriginDialog_) {
        spawnOriginDraft_ = spawnOrigin_;  // erst Ok uebernimmt
        ImGui::OpenPopup("###spawnorigin");
        showSpawnOriginDialog_ = false;
    }
    if (!ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogSpawnOrigin)) + "###spawnorigin").c_str(),
            nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    ImGui::SeparatorText(tr(Str::OriginPosition));
    int mode = static_cast<int>(spawnOriginDraft_.mode);
    const Str labels[] = {Str::OriginDefault, Str::OriginRoomCentre,
                          Str::OriginOnFloor, Str::OriginOnCeiling,
                          Str::OriginOnWall, Str::OriginCustom};
    for (int i = 0; i < 6; ++i) ImGui::RadioButton(tr(labels[i]), &mode, i);
    spawnOriginDraft_.mode = static_cast<playback::OriginMode>(mode);

    ImGui::BeginDisabled(spawnOriginDraft_.mode != playback::OriginMode::Custom);
    ImGui::SetNextItemWidth(220.0f);
    shared::dragFloat3Finite("##customOrigin", &spawnOriginDraft_.custom.x, 1.0f, -100000.0f,
                      100000.0f, "%.1f");
    ImGui::EndDisabled();

    // Was dabei herauskommt, sofort anzeigen. Der alte Dialog liess einen
    // raten, wo "an der Wand" liegt.
    const auto resolved = spawnOriginDraft_.resolve(roomSize_, settings_.worldScale);
    ImGui::TextDisabled("-> %.1f  %.1f  %.1f", static_cast<double>(resolved.x),
                        static_cast<double>(resolved.y),
                        static_cast<double>(resolved.z));

    ImGui::Separator();
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) {
        spawnOrigin_ = spawnOriginDraft_;
        previewDirty_ = true;   // der Effekt springt sofort an den neuen Ort
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button(tr(Str::MsgCancel), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void App::drawColourDialogs() {
    struct ColourEntry {
        bool* show;
        bool* overridden;
        float* value;
        Str title;
        const theme::Color* themeColour;
    };
    const theme::Palette& palette = activeTheme(settings_).palette;
    const ColourEntry entries[] = {
        {&showWallColourDialog_, &wallColourOverridden_, wallColour_,
         Str::ColorWall, &palette.roomWall},
        {&showBackgroundColourDialog_, &backgroundColourOverridden_,
         backgroundColour_, Str::ColorBackground, &palette.viewportBg},
    };

    for (const auto& entry : entries) {
        const std::string id = std::string("###colour") +
                               std::to_string(static_cast<int>(entry.title));
        if (*entry.show) {
            // Beim Oeffnen mit der aktuellen Farbe vorbelegen — sonst springt
            // die Ansicht beim ersten Anfassen auf einen fremden Wert.
            if (!*entry.overridden) {
                entry.value[0] = entry.themeColour->r;
                entry.value[1] = entry.themeColour->g;
                entry.value[2] = entry.themeColour->b;
            }
            // Fuer Abbrechen: den Stand beim Oeffnen merken. Vorher gab es
            // nur "Zuruecksetzen" und "Ok" — wer sich verklickt hatte, kam
            // nicht mehr zu seiner Farbe zurueck.
            colourBackup_[0] = entry.value[0];
            colourBackup_[1] = entry.value[1];
            colourBackup_[2] = entry.value[2];
            colourBackupOverridden_ = *entry.overridden;
            ImGui::OpenPopup(id.c_str());
            *entry.show = false;
        }
        if (ImGui::BeginPopupModal((std::string(tr(entry.title)) + id).c_str(),
                                   nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (shared::colorPicker3WithOriginal("##picker", entry.value, colourBackup_)) {
                *entry.overridden = true;
                geometryDirty_ = true;
            }
            ImGui::Separator();
            if (ImGui::Button(tr(Str::ColorReset), ImVec2(160, 0))) {
                *entry.overridden = false;
                geometryDirty_ = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            if (ImGui::Button(tr(Str::MsgCancel), ImVec2(120, 0))) {
                entry.value[0] = colourBackup_[0];
                entry.value[1] = colourBackup_[1];
                entry.value[2] = colourBackup_[2];
                *entry.overridden = colourBackupOverridden_;
                geometryDirty_ = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
}

namespace {
// Keep the units and explanation at the point where the artist makes a change.
void windTip(const char* text) { if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s",text); }
bool windSpin(const char* label,float* value,float step,float lo,float hi,const char* fmt="%.2f",const char* tip=nullptr) {
    const float old=*value;
    const float width=std::min(ImGui::CalcItemWidth(),125.0f);
    ImGui::PushID(label);
    ImGui::BeginGroup();
    ImGui::SetNextItemWidth(std::max(28.0f,width-shared::spinnerWidth()));
    bool changed=shared::dragFloatFinite("##value",value,step,lo,hi,fmt);
    if(tip)windTip(tip);
    ImGui::SameLine(0,0);
    const int d=shared::spinner("value");
    if(d==shared::kSpinReset) { if(lo<=0&&hi>=0) {*value=0;changed=true;} }
    else if(d) {*value=std::clamp(float(std::floor((double(old)+d*step)/step+0.500001)*step),lo,hi);changed=true;}
    if(label[0]!='#'){ImGui::SameLine();ImGui::TextUnformatted(label);if(tip)windTip(tip);}
    ImGui::EndGroup();
    ImGui::PopID();
    return changed&&shared::keepFinite(value,&old,1,lo,hi);
}
bool windVec(const char* label,wind::Vec& v,const char* tip="X, Y, Z components in game units (or units/s for velocity).") {
    ImGui::PushID(label);
    const float width=std::max(72.0f,ImGui::GetContentRegionAvail().x/3-8);
    float a[3]={v.x,v.y,v.z};bool changed=false;
    for(int i=0;i<3;++i){ImGui::PushID(i);if(i)ImGui::SameLine();ImGui::SetNextItemWidth(width);
        changed|=windSpin("##axis",&a[i],1,-100000,100000,"%.2f",tip);ImGui::PopID();}
    ImGui::TextUnformatted(label);windTip(tip);ImGui::PopID();
    if(changed)v=wind::Vec(a[0],a[1],a[2]);return changed;
}
bool windRange(const char* label,int& lo,int& hi) {
    float a[2]={lo/60.0f,hi/60.0f};
    ImGui::PushID(label);
    bool changed=windSpin(tr(Str::WindUIMin),&a[0],0.05f,1.0f/60,3600,"%.2f","Minimum duration in seconds.");
    changed|=windSpin(tr(Str::WindUIMax),&a[1],0.05f,1.0f/60,3600,"%.2f","Maximum duration in seconds.");
    if(changed){lo=std::max(1,int(std::round(a[0]*60)));hi=std::max(lo,int(std::round(a[1]*60)));}
    ImGui::PopID();return changed;
}
bool windTiming(wind::Zone& z,bool local) {
    bool changed=false;
    if(local) {
        changed|=ImGui::Checkbox(tr(Str::WindUIVariableTiming),&z.intermittent);windTip("Alternate randomly timed active and calm periods.");
        ImGui::BeginDisabled(!z.intermittent);
        float lo=z.strengthMin*100,hi=z.strengthMax*100;
        if(windSpin(tr(Str::WindUIMinFlow),&lo,1,0,100,"%.1f","Minimum active strength, percent of configured airflow.")) {
            z.strengthMin=lo/100;z.strengthMax=std::max(z.strengthMin,z.strengthMax);changed=true;
        }
        if(windSpin(tr(Str::WindUIMaxFlow),&hi,1,0,100,"%.1f","Maximum active strength, percent of configured airflow.")) {
            z.strengthMax=hi/100;z.strengthMin=std::min(z.strengthMin,z.strengthMax);changed=true;
        }
    }
    bool calm=z.calmChance>0;
    if(ImGui::Checkbox(tr(Str::WindUICalmEnable),&calm)){
        z.calmChance=calm?(z.mode==wind::Gusting||local?0.5f:0.3f):0;changed=true;
    }
    windTip("Allow wind to transition toward zero during calm periods.");
    ImGui::TextUnformatted(tr(Str::WindUIActiveDuration));changed|=windRange("active",z.durationMin,z.durationMax);
    ImGui::BeginDisabled(!calm);
    ImGui::TextUnformatted(tr(Str::WindUICalmDuration));changed|=windRange("calm",z.calmMin,z.calmMax);
    float chance=z.calmChance*100;
    if(shared::sliderFloatFinite(tr(Str::WindUICalmProbability),&chance,0,100,"%.0f",0,1.0f)){z.calmChance=chance/100;changed=true;}
    windTip("Probability that the next randomly selected interval is calm.");
    ImGui::EndDisabled();
    float rate=z.maxDelta*60;
    if(windSpin(local?tr(Str::WindUIStrengthTransition):tr(Str::WindUITransition),&rate,1,0.001f,100000,"%.2f",
        local?"Maximum change of normalized strength per second (1 = 100%).":"Maximum velocity change per second, units/s per second.")){z.maxDelta=rate/60;changed=true;}
    if(local)ImGui::EndDisabled();
    return changed;
}
constexpr ImU32 flowColors[]={IM_COL32(77,153,230,255),IM_COL32(220,155,55,255),IM_COL32(56,180,125,255)};
void windGraph(const float* const* data,int series,int count,float xMin,float xMax,float yMin,float yMax,
               const char* xLabel,const char* yLabel,float knots=0,float core=-1.0f) {
    if(count<1)return;
    const ImVec2 p=ImGui::GetCursorScreenPos(),size(std::max(190.0f,ImGui::GetContentRegionAvail().x),158);
    ImGui::Dummy(size);auto* dl=ImGui::GetWindowDrawList();
    const ImU32 fg=ImGui::GetColorU32(ImGuiCol_Text),grid=ImGui::GetColorU32(ImGuiCol_Border);
    const float x=p.x+52,y=p.y+size.y-36,w=std::max(40.0f,size.x-(knots>0?110:64)),h=size.y-55;
    auto pt=[&](float t,float v){return ImVec2(x+(t-xMin)/std::max(.001f,xMax-xMin)*w,y-(v-yMin)/std::max(.001f,yMax-yMin)*h);};
    char buf[64];dl->AddText({p.x,p.y},fg,yLabel);
    if(knots>0)dl->AddText({x+w+5,p.y},fg,"knots");
    for(int i=0;i<=4;++i){const float v=yMin+(yMax-yMin)*i/4;const float py=pt(xMin,v).y;
        dl->AddLine({x,py},{x+w,py},grid);std::snprintf(buf,sizeof(buf),"%.1f",v);
        dl->AddText({x-ImGui::CalcTextSize(buf).x-4,py-6},fg,buf);
        if(knots>0){std::snprintf(buf,sizeof(buf),"%.1f",v*knots);dl->AddText({x+w+5,py-6},fg,buf);}
        const float t=xMin+(xMax-xMin)*i/4,px=pt(t,yMin).x;
        dl->AddLine({px,y-h},{px,y},grid);std::snprintf(buf,sizeof(buf),"%.1f",t);
        dl->AddText({px-ImGui::CalcTextSize(buf).x/2,y+3},fg,buf);
    }
    dl->AddText({x+(w-ImGui::CalcTextSize(xLabel).x)/2,y+20},fg,xLabel);
    if(core>=0&&core>=xMin&&core<=xMax){const float px=pt(core,yMin).x;dl->AddLine({px,y-h},{px,y},IM_COL32(210,210,210,180));dl->AddText({px+3,y-h+2},fg,"Core");}
    for(int j=0;j<series;++j)for(int i=1;i<count;++i){
        const float a=xMin+(xMax-xMin)*(i-1)/std::max(1,count-1),b=xMin+(xMax-xMin)*i/std::max(1,count-1);
        dl->AddLine(pt(a,data[j][i-1]),pt(b,data[j][i]),flowColors[j],1.8f);
    }
    const auto m=ImGui::GetIO().MousePos;
    if(ImGui::IsItemHovered()&&m.x>=x&&m.x<=x+w&&m.y>=y-h&&m.y<=y){
        const int i=std::clamp(int((m.x-x)/w*(count-1)+.5f),0,count-1);
        ImGui::BeginTooltip();ImGui::Text("%s: %.2f",xLabel,xMin+(xMax-xMin)*i/std::max(1,count-1));
        for(int j=0;j<series;++j){ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[j]),"%.2f %s",data[j][i],yLabel);}
        ImGui::EndTooltip();
    }
}
void liveWindGraph(const std::vector<float>& history,bool local,float worldScale) {
    if(history.empty()){ImGui::TextDisabled(tr(Str::WindUINoSamples));return;}
    const float knots=.5924838f/std::max(.001f,worldScale);
    std::vector<float> values=history;
    if(local)for(float& v:values)v*=100;
    float hi=local?100.0f:std::max(1.0f,*std::max_element(values.begin(),values.end()));
    if(local) ImGui::Text("Current wind strength: %.1f%%",values.back());
    else ImGui::Text("Current speed: %.1f units/s   %.2f knots",values.back(),values.back()*knots);
    const float* data[]={values.data()};
    windGraph(data,1,int(values.size()),-std::max(.1f,float(values.size()-1)*.1f),0,0,hi,"Time before now (s)",local?"Strength (%)":"Speed (units/s)",local?0:knots);
}
bool windProfile(const char* label,int& value,const char* const* names,const char* const* tips,int count) {
    bool changed=false;
    if(ImGui::BeginCombo(label,names[value])) {
        for(int i=0;i<count;++i){
            if(ImGui::Selectable(names[i],value==i)){value=i;changed=true;}
            windTip(tips[i]);if(value==i)ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    windTip(tips[value]);return changed;
}
void cylinderDiagram(const wind::Cylinder& c,bool boundary) {
    const ImVec2 p=ImGui::GetCursorScreenPos();
    const ImVec2 size(std::max(85.0f,ImGui::GetContentRegionAvail().x),145);
    ImGui::Dummy(size);auto* dl=ImGui::GetWindowDrawList();
    const ImU32 outer=IM_COL32(222,175,65,255),blue=IM_COL32(77,153,230,255);
    const float scale=std::min((size.x-10)/(2*c.radius),(size.y-24)/(c.height+.62f*c.radius));
    const float r=c.radius*scale,h=c.height*scale,x=p.x+size.x*.5f,y=p.y+(size.y-14+h)*.5f;
    auto shell=[&](float radius,float bottom,float top,ImU32 edge,ImU32 fill) {
        if(radius<=.001f || top<=bottom)return;
        const float rr=radius*scale, a=y-top*scale,b=y-bottom*scale;
        dl->AddRectFilled({x-rr,a},{x+rr,b},fill);
        dl->AddEllipseFilled({x,b},{rr,rr*.31f},fill);
        dl->AddEllipseFilled({x,a},{rr,rr*.31f},fill);
        dl->AddEllipse({x,b},{rr,rr*.31f},edge,0,32,1);
        dl->AddEllipse({x,a},{rr,rr*.31f},edge,0,32,1.4f);
        dl->AddLine({x-rr,a},{x-rr,b},edge);dl->AddLine({x+rr,a},{x+rr,b},edge);
    };
    shell(c.radius,0,c.height,outer,IM_COL32(222,175,65,20));
    if(boundary){
        shell(c.radius-c.edge,c.axialEdge,c.height-c.axialEdge,blue,IM_COL32(77,153,230,55));
        if(c.axialEdge>0){shell(c.radius,0,c.axialEdge,outer,IM_COL32(222,175,65,75));shell(c.radius,c.height-c.axialEdge,c.height,outer,IM_COL32(222,175,65,75));}
    }else shell(c.core,0,c.height,blue,IM_COL32(77,153,230,65));
    dl->AddLine({x,y+4},{x,y-h-8},ImGui::GetColorU32(ImGuiCol_Text));
    if(boundary && r>10 && h>12){
        const float cy=y-h*.5f;
        auto arrow=[&](ImVec2 a,ImVec2 b,ImU32 color){
            float dx=b.x-a.x,dy=b.y-a.y,len=std::sqrt(dx*dx+dy*dy);
            if(len<3)return;dx/=len;dy/=len;
            dl->AddLine(a,b,color,1.5f);
            dl->AddLine(b,{b.x-dx*4-dy*3,b.y-dy*4+dx*3},color,1.5f);
            dl->AddLine(b,{b.x-dx*4+dy*3,b.y-dy*4-dx*3},color,1.5f);
        };
        if(c.flow.x!=0){const float d=c.flow.x>0?1.f:-1.f;
            for(int k=0;k<2;++k){const float a=.15f+k*3.14159265f,b=a+d*1.5f;ImVec2 last{x+r*.70f*std::cos(a),cy+r*.22f*std::sin(a)};
                for(int i=1;i<=10;++i){float t=a+(b-a)*i/10;ImVec2 q{x+r*.70f*std::cos(t),cy+r*.22f*std::sin(t)};if(i==10)arrow(last,q,flowColors[0]);else dl->AddLine(last,q,flowColors[0],1.5f);last=q;}
            }
        }
        if(c.flow.y!=0)for(float sign:{-1.f,1.f}){ImVec2 a{x+sign*r*.18f,cy},b{x+sign*r*.88f,cy};if(c.flow.y<0)std::swap(a,b);arrow(a,b,flowColors[1]);}
        if(c.flow.z!=0){ImVec2 a{x+r*.36f,cy+h*.30f},b{x+r*.36f,cy-h*.30f};if(c.flow.z<0)std::swap(a,b);arrow(a,b,flowColors[2]);}
    }
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",boundary?"Amber: boundary fade; blue: full-strength region.":"Blue: vortex core; amber: outer cylinder.");
}
void boxDiagram(const wind::Zone& z) {
    const ImVec2 p=ImGui::GetCursorScreenPos();const ImVec2 size(std::max(100.f,ImGui::GetContentRegionAvail().x),120);
    ImGui::Dummy(size);auto* dl=ImGui::GetWindowDrawList();
    const float x=z.maximum.x-z.minimum.x,y=z.maximum.y-z.minimum.y,h=z.maximum.z-z.minimum.z;
    const float scale=std::min((size.x-16)/std::max(.01f,x+y*.6f),(size.y-12)/std::max(.01f,h+y*.35f));
    const ImVec2 o(p.x+(size.x-(x+y*.6f)*scale)*.5f,p.y+(size.y+(h+y*.35f)*scale)*.5f);
    auto pt=[&](float a,float b,float c){return ImVec2(o.x+(a+b*.6f)*scale,o.y-(c+b*.35f)*scale);};
    ImVec2 q[8];for(int i=0;i<8;++i)q[i]=pt(i&1?x:0,i&2?y:0,i&4?h:0);
    const ImU32 edge=IM_COL32(222,175,65,255),fill=IM_COL32(222,175,65,35);
    dl->AddQuadFilled(q[0],q[1],q[5],q[4],fill);dl->AddQuadFilled(q[1],q[3],q[7],q[5],fill);dl->AddQuadFilled(q[4],q[5],q[7],q[6],fill);
    for(int i=0;i<8;++i)for(int bit=1;bit<=4;bit*=2)if(!(i&bit))dl->AddLine(q[i],q[i|bit],edge);
    const auto v=z.current;const float len=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
    if(len>.001f){
        const float l=std::min({x,y,h})*.42f/len;auto a=pt(x*.5f-v.x*l,y*.5f-v.y*l,h*.5f-v.z*l),b=pt(x*.5f+v.x*l,y*.5f+v.y*l,h*.5f+v.z*l);
        const float dx=b.x-a.x,dy=b.y-a.y,d=std::sqrt(dx*dx+dy*dy);
        if(d>1){const float u=dx/d,w=dy/d;dl->AddLine(a,b,flowColors[0],2);dl->AddLine(b,{b.x-u*6-w*4,b.y-w*6+u*4},flowColors[0],2);dl->AddLine(b,{b.x-u*6+w*4,b.y-w*6-u*4},flowColors[0],2);}
    }
}
void flowIcon(int component,float v) {
    const ImVec2 p=ImGui::GetCursorScreenPos();ImGui::Dummy({32,28});auto* dl=ImGui::GetWindowDrawList();
    const ImU32 color=v==0?ImGui::GetColorU32(ImGuiCol_TextDisabled):flowColors[component];
    const float x=p.x+16,y=p.y+14,d=v>=0?1.f:-1.f;
    auto head=[&](ImVec2 tip,float dx,float dy){
        dl->AddLine(tip,{tip.x-dx*3.5f-dy*2.5f,tip.y-dy*3.5f+dx*2.5f},color,1.4f);
        dl->AddLine(tip,{tip.x-dx*3.5f+dy*2.5f,tip.y-dy*3.5f-dx*2.5f},color,1.4f);
    };
    auto arrow=[&](ImVec2 a,ImVec2 b){float dx=b.x-a.x,dy=b.y-a.y,len=std::sqrt(dx*dx+dy*dy);dl->AddLine(a,b,color,1.5f);head(b,dx/len,dy/len);};
    if(component==0){for(int k=0;k<3;++k){float a=k*2.0944f-.6f,b=a+d*1.02f;ImVec2 last{x+10*std::cos(a),y+10*std::sin(a)};for(int i=1;i<=12;++i){float t=a+(b-a)*i/12;ImVec2 q{x+10*std::cos(t),y+10*std::sin(t)};dl->AddLine(last,q,color,1.5f);last=q;}head(last,-d*std::sin(b),d*std::cos(b));}}
    else if(component==1){for(int k=0;k<4;++k){float a=k*1.5707963f,dx=std::cos(a),dy=std::sin(a);float lo=6,hi=12;if(d<0)std::swap(lo,hi);arrow({x+lo*dx,y+lo*dy},{x+hi*dx,y+hi*dy});}}
    else for(int k=-1;k<=1;++k)arrow({x+6*k,y+9*d},{x+6*k,y-9*d});
    ImGui::SameLine();
}
void windTimingGraph(const wind::Zone& z,bool local) {
    const float lo=z.durationMin/60.0f,hi=z.durationMax/60.0f;
    const float c=(z.calmMin+z.calmMax)/120.0f;
    float minV=local?z.strengthMin:1,maxV=local?z.strengthMax:1,nomV=(minV+maxV)/2;
    if(!local) {
        auto near=[](float a,float b){return a<=0&&b>=0?0.0f:std::min(std::fabs(a),std::fabs(b));};
        auto far=[](float a,float b){return std::max(std::fabs(a),std::fabs(b));};
        const auto& a=z.velocityMin;const auto& b=z.velocityMax;
        minV=camera::length({near(a.x,b.x),near(a.y,b.y),near(a.z,b.z)});
        maxV=camera::length({far(a.x,b.x),far(a.y,b.y),far(a.z,b.z)});
        // Deterministic midpoint quadrature of expected target speed.
        double sum=0;for(int i=0;i<8;++i)for(int j=0;j<8;++j)for(int k=0;k<8;++k)
            sum+=camera::length({a.x+(b.x-a.x)*(i+.5f)/8,a.y+(b.y-a.y)*(j+.5f)/8,a.z+(b.z-a.z)*(k+.5f)/8});
        nomV=float(sum/512);
    }
    const bool hasCalm=z.calmChance>0;
    const float calmLo=hasCalm?z.calmMin/60.0f:0,calmHi=hasCalm?z.calmMax/60.0f:0;
    const float horizon=std::max(0.01f,hi+calmHi);
    const float activeNom=(lo+hi)/2;
    const float expectedActive=(1-z.calmChance)*activeNom;
    const float expectedCalm=z.calmChance*c;
    const float duty=expectedActive+expectedCalm>0?expectedActive/(expectedActive+expectedCalm):0;
    ImGui::Text(tr(Str::WindUIDuty),100*duty);
    const float rate=std::max(0.0001f,z.maxDelta*60);
    const ImVec2 p=ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x,140);
    ImGui::Dummy(size);auto* dl=ImGui::GetWindowDrawList();
    const float x=p.x+52,y=p.y+size.y-35,w=std::max(10.0f,size.x-65),h=size.y-52;
    dl->AddLine({x,y-h},{x,y},IM_COL32(140,140,140,255));dl->AddLine({x,y},{x+w,y},IM_COL32(140,140,140,255));
    auto value=[&](float t,float target,float dur){
        const float reached=std::min(target,rate*dur);
        if(!hasCalm)return std::min(target,rate*t);
        return t<=dur?std::min(target,rate*t):std::max(0.0f,reached-rate*(t-dur));
    };
    auto pt=[&](float t,float v){return ImVec2(x+t/horizon*w,y-v/std::max(1.0f,maxV)*h);};
    for(int i=0;i<100;++i){
        float a=horizon*i/100,b=horizon*(i+1)/100;
        dl->AddQuadFilled(pt(a,value(a,minV,lo)),pt(a,value(a,maxV,hi)),pt(b,value(b,maxV,hi)),pt(b,value(b,minV,lo)),IM_COL32(80,150,220,40));
    }
    auto curve=[&](float target,float dur,ImU32 color,bool dashed){
        for(int i=0;i<100;++i)if(!dashed||i%3!=2){float a=horizon*i/100,b=horizon*(i+1)/100;dl->AddLine(pt(a,value(a,target,dur)),pt(b,value(b,target,dur)),color,dashed?1.5f:2);}
    };
    curve(minV,lo,IM_COL32(55,174,110,255),true);curve(maxV,hi,IM_COL32(224,85,85,255),true);
    curve(nomV,(lo+hi)/2,IM_COL32(80,150,220,255),false);
    char label[32];const auto fg=ImGui::GetColorU32(ImGuiCol_Text);
    dl->AddText({p.x,p.y},fg,local?"Wind strength (%)":"Wind speed (units/s)");
    for(int i=0;i<=4;++i){
        const float f=i/4.f,py=y-h*f,px=x+w*f;
        std::snprintf(label,sizeof(label),"%.1f",f*std::max(1.0f,maxV)*(local?100:1));
        dl->AddText({x-ImGui::CalcTextSize(label).x-4,py-6},fg,label);
        std::snprintf(label,sizeof(label),"%.1f",horizon*f);
        dl->AddText({px-ImGui::CalcTextSize(label).x/2,y+3},fg,label);
    }
    if(hasCalm) {
        auto band=[&](float start,float end,ImU32 color) {
            const auto a=pt(start,0),b=pt(end,0);
            dl->AddLine({a.x,y-h},{a.x,y},color);
            dl->AddLine({b.x,y-h},{b.x,y},color);
        };
        band(lo,hi,IM_COL32(80,150,220,60));
        // Earliest/latest possible start of next active interval, conditioned
        // on one active interval followed by exactly one calm interval.
        band(lo+calmLo,hi+calmHi,IM_COL32(224,180,85,100));
    }
    dl->AddText({x+w/2-20,y+19},fg,tr(Str::WindUITime));
    ImGui::TextColored({.2f,.7f,.4f,1},tr(Str::WindUIMin));ImGui::SameLine();ImGui::TextColored({.3f,.6f,.9f,1},tr(Str::WindUINominal));
    ImGui::SameLine();ImGui::TextColored({.9f,.3f,.3f,1},tr(Str::WindUIMax));
    if(hasCalm) {
        ImGui::TextDisabled(tr(Str::WindUITimingRanges),lo,hi,calmLo,calmHi);
        ImGui::TextDisabled(tr(Str::WindUIConditional));
    } else ImGui::TextDisabled(tr(Str::WindUINoCalm));
    ImGui::TextDisabled(local?tr(Str::WindUIRelativeFlow):tr(Str::WindUIFromRest));
}
}
void App::drawWindDialog() {
    if(showWindDialog_){
        if(!windDialogOpen_){
            windSettingsBefore_=settings_;
            windSelectionBefore_=selectedWindZone_;
            windLiveGraphBefore_=windLiveGraph_;
            windDialogOpen_=true;
        }
        ImGui::SetNextWindowFocus();
        showWindDialog_=false;
    }
    if(!windDialogOpen_)return;
    const auto* viewport=ImGui::GetMainViewport();
    const ImVec2 work=viewport->WorkSize;
    const ImVec2 size(std::min(580.0f,std::max(100.0f,work.x-20)),
                      std::min(680.0f,std::max(100.0f,work.y-20)));
    ImGui::SetNextWindowSize(size,ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x+work.x-size.x-10,
                                   viewport->WorkPos.y+40),ImGuiCond_FirstUseEver);
    bool keepOpen=true,accept=false,cancel=false,changed=false;
    if(ImGui::Begin((std::string(tr(Str::DialogWind))+"###wind").c_str(),&keepOpen,
                    ImGuiWindowFlags_NoScrollbar)){
    // Scroll the properties, not the OK/Cancel actions. The viewport remains
    // accessible while the dialog is visible.
    const float footer=ImGui::GetFrameHeightWithSpacing()*2;
    const bool contents=ImGui::BeginChild("windProperties",ImVec2(0,-footer));
    if(contents){
    if(shared::beginSheetBar("windTabs")){
        if(ImGui::BeginTabItem(tr(Str::WindUIGlobal))){
            shared::beginSheetPage();
            editWindZones_=false;
            windDragZone_=windDragHandle_=-1;
            const char* labels[]={tr(Str::WindUIConstant),tr(Str::WindUINormal),tr(Str::WindUIGusting)};
            for(int i=0;i<3;++i){
                ImGui::PushID(i);
                int used=0;
                for(bool on:settings_.windEnabled)if(on)++used;
                for(const auto& item:settings_.localWind)if(item.enabled)++used;
                ImGui::BeginDisabled(!settings_.windEnabled[i]&&used>=wind::Field::Capacity);
                changed|=ImGui::Checkbox(labels[i],&settings_.windEnabled[i]);
                ImGui::EndDisabled();
                ImGui::SameLine();
                if(ImGui::TreeNode(tr(Str::WindUISettings))){
                    auto& z=settings_.globalWind[i];
                    if(i==0){changed|=windVec(tr(Str::WindUIVelocity),z.current,"Constant wind velocity XYZ in units/s.");
                        ImGui::Checkbox(tr(Str::WindUILiveGraph),&windLiveGraph_);windTip("Record recent actual wind speed at 10 Hz.");
                        if(windLiveGraph_)liveWindGraph(globalWindHistory_[i],false,settings_.worldScale);}
                    else{
                        changed|=windVec(tr(Str::WindUIMinXYZ),z.velocityMin);changed|=windVec(tr(Str::WindUIMaxXYZ),z.velocityMax);
                        z.velocityMax.x=std::max(z.velocityMin.x,z.velocityMax.x);z.velocityMax.y=std::max(z.velocityMin.y,z.velocityMax.y);z.velocityMax.z=std::max(z.velocityMin.z,z.velocityMax.z);
                        changed|=windTiming(z,false);
                        ImGui::Checkbox(tr(Str::WindUILiveGraph),&windLiveGraph_);windTip("Show actual recent wind speed instead of the predicted timing profile.");
                        if(windLiveGraph_)liveWindGraph(globalWindHistory_[i],false,settings_.worldScale);
                        else windTimingGraph(z,false);
                    }
                    if(ImGui::Button(tr(Str::WindUIRestore))){z=i==0?wind::Zone::constant(wind::Vec(0,800,0)):wind::Zone(static_cast<wind::Mode>(i));changed=true;}
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            const auto current=windField_.velocity();
            ImGui::Text(tr(Str::WindUICurrentGlobal),current.x,current.y,current.z);
            shared::endSheetPage();ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem(tr(Str::WindUILocal))){
            shared::beginSheetPage();
            if(!editWindZones_)settings_.drawWindZones=true;
            editWindZones_=true;
            ImGui::TextWrapped("%s",tr(Str::WindUIEditHint));
            auto& zones=settings_.localWind;
            int used=0;for(bool b:settings_.windEnabled)if(b)++used;for(const auto& item:zones)if(item.enabled)++used;
            ImGui::Text(tr(Str::WindUICapacity),used,int(wind::Field::Capacity));
            ImGui::BeginDisabled(zones.size()>=wind::Field::Capacity);
            auto add=[&](int type){
                layout::Settings::LocalWind item;
                if(type==0){
                    item.name="AABB";
                    item.zone=wind::Zone::local(wind::Vec(-50,-50,0),wind::Vec(50,50,100),wind::Vec(0,800,0));
                }else{
                    wind::Cylinder c;
                    item.name=tr(type==1?Str::WindUIRankine:Str::WindUIAxialCylinder);
                    if(type==2)c.flow=wind::Vec(0,0,800);
                    item.zone=wind::Zone::cylindrical(c);
                }
                item.enabled=used<wind::Field::Capacity;
                if(item.enabled)++used;
                zones.push_back(item);selectedWindZone_=int(zones.size())-1;changed=true;
            };
            if(ImGui::Button(tr(Str::WindUIAddBox)))add(0);
            ImGui::SameLine();
            if(ImGui::Button(tr(Str::WindUIAddCylinder)))add(1);
            if(ImGui::Button(tr(Str::WindUIAddAxial)))add(2);
            ImGui::EndDisabled();
            if(ImGui::BeginChild("windZoneList",ImVec2(0,100),ImGuiChildFlags_Borders)){
                for(int i=0;i<int(zones.size());++i){
                    ImGui::PushID(i);ImGui::BeginDisabled(!zones[i].enabled&&used>=wind::Field::Capacity);
                    if(ImGui::Checkbox("##active",&zones[i].enabled)){
                        used+=zones[i].enabled?1:-1;
                        changed=true;
                    }
                    ImGui::EndDisabled();ImGui::SameLine();
                    if(ImGui::Selectable((zones[i].name+"###zone").c_str(),selectedWindZone_==i))selectedWindZone_=i;
                    ImGui::PopID();
                }
            }ImGui::EndChild();
            if(!zones.empty()){
                selectedWindZone_=std::clamp(selectedWindZone_,0,int(zones.size())-1);
                ImGui::BeginDisabled(zones.size()>=wind::Field::Capacity);
                if(ImGui::Button(tr(Str::WindUIDuplicate))){auto item=zones[selectedWindZone_];item.name+=tr(Str::WindUICopySuffix);item.enabled=item.enabled&&used<wind::Field::Capacity;zones.push_back(item);selectedWindZone_=int(zones.size())-1;changed=true;}
                ImGui::EndDisabled();ImGui::SameLine();
                if(ImGui::Button(tr(Str::WindUIDelete))){
                    zones.erase(zones.begin()+selectedWindZone_);
                    selectedWindZone_=std::max(0,selectedWindZone_-1);changed=true;
                    windDragZone_=windDragHandle_=-1;
                    focusWindZonePending_=-1;
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(zones.empty()||startTabActive_);
                if(ImGui::Button(tr(Str::WindUIFocus))){
                    focusWindZonePending_=selectedWindZone_;
                }
                ImGui::EndDisabled();
            }
            if(!zones.empty()){
                auto& item=zones[selectedWindZone_];auto& z=item.zone;auto& c=z.cylinder;
                shared::TypedOwnerScope windOwner(&item);
                char name[128]={};std::snprintf(name,sizeof(name),"%s",item.name.c_str());
                if(ImGui::InputText(tr(Str::WindUIZoneName),name,sizeof(name))){item.name=name;changed=true;}
                const bool cyl=z.mode==wind::LocalCylinder;
                ImGui::TextUnformatted(cyl?tr(Str::WindUICylinderZone):tr(Str::WindUIBoxZone));
                if(cyl){
                    const char* names[]={tr(Str::WindUICustom),tr(Str::WindUICircular),tr(Str::WindUITornado),tr(Str::WindUIDust),tr(Str::WindUIFan),tr(Str::WindUISwirlFan),tr(Str::WindUIHelical),tr(Str::WindUIDownwash),tr(Str::WindUIInflow)};
                    const wind::Vec values[]={wind::Vec(),{500,0,0},{500,-100,200},{300,-50,100},{0,0,800},{100,0,800},{500,0,200},{50,200,-800},{0,-200,0}};
                    const char* tips[]={"Custom airflow values.","Pure rotation around axis.","Rotation with inward flow and uplift.","Weaker rotating inflow and uplift.","Axial fan flow with hub.","Axial fan flow with rotation.","Rotation plus axial flow.","Downward and outward airflow.","Inward flow toward axis."};
                    int preset=0;for(int i=1;i<9;++i)if(c.flow.x==values[i].x&&c.flow.y==values[i].y&&c.flow.z==values[i].z&&c.tangential==wind::Rankine&&c.axial==(i==4||i==5?wind::Hub:wind::Uniform))preset=i;
                    if(windProfile(tr(Str::WindUIPreset),preset,names,tips,9)&&preset>0){
                        c.flow=values[preset];c.tangential=wind::Rankine;c.axial=preset==4||preset==5?wind::Hub:wind::Uniform;changed=true;
                    }
                }
                if(shared::beginSheetBar("zoneProperties")){
                    if(ImGui::BeginTabItem(tr(Str::WindUIGeometry))){
            shared::beginSheetPage();
                        if(cyl){
                            changed|=windVec(tr(Str::WindUIBase),c.origin,"World coordinates of the center of the cylinder base (units).");
                            const wind::Vec before=c.axis;changed|=windVec(tr(Str::WindUIAxis),c.axis,"Cylinder direction vector; 0,0,1 points upward.");if(c.axis.x==0&&c.axis.y==0&&c.axis.z==0)c.axis=before;
                            ImGui::BeginGroup();
                            ImGui::PushItemWidth(std::min(100.0f,ImGui::GetContentRegionAvail().x*.25f));
                            changed|=windSpin(tr(Str::WindUIRadius),&c.radius,1,1,65536,"%.2f","Maximum radial extent of the wind zone (units).");
                            changed|=windSpin(tr(Str::WindUIHeight),&c.height,1,1,65536,"%.2f","Cylinder length along its axis (units).");
                            changed|=windSpin(tr(Str::WindUICore),&c.core,0.1f,0.01f,c.radius*0.999f,"%.2f","Radius of peak Rankine tangential wind speed (units); not a physical barrier.");c.core=std::clamp(c.core,0.01f,c.radius*0.999f);
                            c.edge=std::min(c.edge,c.radius);c.axialEdge=std::min(c.axialEdge,c.height*.5f);ImGui::PopItemWidth();ImGui::EndGroup();ImGui::SameLine();cylinderDiagram(c,false);
                        }else{
                            changed|=windVec(tr(Str::WindUIMinBounds),z.minimum,"Minimum corner of the box, XYZ in world units.");changed|=windVec(tr(Str::WindUIMaxBounds),z.maximum,"Maximum corner of the box, XYZ in world units.");
                            z.maximum.x=std::max(z.maximum.x,z.minimum.x+0.01f);z.maximum.y=std::max(z.maximum.y,z.minimum.y+0.01f);z.maximum.z=std::max(z.maximum.z,z.minimum.z+0.01f);
                            boxDiagram(z);
                        }
                        shared::endSheetPage();ImGui::EndTabItem();
                    }
                    if(ImGui::BeginTabItem(tr(Str::WindUIAirflow))){
            shared::beginSheetPage();
                        if(cyl){
                            flowIcon(0,c.flow.x);changed|=windSpin(tr(Str::WindUITangential),&c.flow.x,1,-100000,100000,"%.2f","Rotational speed around the axis (units/s); negative reverses rotation.");
                            flowIcon(1,c.flow.y);changed|=windSpin(tr(Str::WindUIRadialOut),&c.flow.y,1,-100000,100000,"%.2f","Radial flow (units/s): positive outward, negative inward.");
                            flowIcon(2,c.flow.z);changed|=windSpin(tr(Str::WindUIAxialForward),&c.flow.z,1,-100000,100000,"%.2f","Axial flow (units/s): positive toward end, negative toward base.");
                            int t=int(c.tangential),a=int(c.axial),h=int(c.heightProfile);
                            const char* tOptions[]={tr(Str::WindUIRankine),tr(Str::WindUISolidBody)};
                            const char* tTips[]={"Speed peaks at core radius then decreases outward.","Rotational speed increases linearly with radius before boundary blending."};
                            if(windProfile(tr(Str::WindUITangentialProfile),t,tOptions,tTips,2)){c.tangential=static_cast<wind::TangentialProfile>(t);changed=true;}
                            const char* aOptions[]={tr(Str::WindUIUniform),tr(Str::WindUIWallFalloff),tr(Str::WindUICenterWeighted),tr(Str::WindUIFanHub)};
                            const char* aTips[]={"Uniform across cross-section before boundary blending.","Additional taper in the outer quarter of the radius.","Strongest at center, decreasing toward outer wall.","Reduced airflow within central hub radius."};
                            if(windProfile(tr(Str::WindUIAxialProfile),a,aOptions,aTips,4)){c.axial=static_cast<wind::AxialProfile>(a);changed=true;}
                            const char* hOptions[]={tr(Str::WindUIUniform),"Fade Toward End","Fade at Both Ends"};
                            const char* hTips[]={"Full strength along axis before boundary blending.","Full at base, smoothly fades to zero at end.","Zero at both ends, full at cylinder midpoint."};
                            if(windProfile("Along-Axis Falloff",h,hOptions,hTips,3)){c.heightProfile=static_cast<wind::HeightProfile>(h);changed=true;}
                            if(c.axial==wind::Hub)changed|=windSpin(tr(Str::WindUIHubRadius),&c.hub,0.1f,0,c.radius*0.999f,"%.2f","Radius over which axial airflow rises from zero near a fan hub (units).");
                            ImGui::BeginGroup();
                            ImGui::PushItemWidth(85);
                            changed|=windSpin("Radial Boundary Blend",&c.edge,0.1f,0,c.radius,"%.2f","Distance from side wall over which all airflow components fade to zero; zero is abrupt. Does not constrain particles.");
                            changed|=windSpin("Axial Boundary Blend",&c.axialEdge,0.1f,0,c.height*.5f,"%.2f","Distance from each end cap over which all airflow components fade to zero; zero is abrupt. Does not constrain particles.");
                            ImGui::PopItemWidth();ImGui::EndGroup();ImGui::SameLine();cylinderDiagram(c,true);
                            float side[101],cap[101];
                            auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);};
                            for(int i=0;i<=100;++i){const float f=i/100.f;
                                side[i]=100*(c.edge>0?smooth(c.radius*(1-f)/c.edge):1);
                                cap[i]=100*(c.axialEdge>0?smooth(c.height*.5f*(1-f)/c.axialEdge):1);}
                            const float* bdata[]={side,cap};ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[0]),"Side wall");ImGui::SameLine();ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[1]),"End caps");
                            windGraph(bdata,2,101,0,100,0,100,"Center to boundary (%)","Airflow strength (%)");
                            // All velocity plots sample the actual solver, including blending.
                            float tangent[101],radial[101],axial[101],along[3][101];float vmax=1;
                            wind::Cylinder probe=c;probe.origin=wind::Vec();probe.axis=wind::Vec(0,0,1);
                            for(int i=0;i<=100;++i){
                                const auto v=probe.velocity(wind::Vec(c.radius*i/100,0,c.height*.5f));
                                tangent[i]=v.y;radial[i]=v.x;axial[i]=v.z;
                                const auto q=probe.velocity(wind::Vec(c.core,0,c.height*i/100));
                                along[0][i]=q.y;along[1][i]=q.x;along[2][i]=q.z;
                                vmax=std::max({vmax,std::fabs(v.x),std::fabs(v.y),std::fabs(v.z),std::fabs(q.x),std::fabs(q.y),std::fabs(q.z)});
                            }
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[0]),"%s",tr(Str::WindUITangential));ImGui::SameLine();ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[1]),"%s",tr(Str::WindUIRadial));ImGui::SameLine();ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(flowColors[2]),"%s",tr(Str::WindUIAxial));
                            const float* profiles[]={tangent,radial,axial};
                            windGraph(profiles,3,101,0,c.radius,-vmax,vmax,"Radius (units), mid-height","Velocity (units/s)",0,c.core);
                            const float* axisData[]={along[0],along[1],along[2]};
                            windGraph(axisData,3,101,0,c.height,-vmax,vmax,"Along axis (units), at core radius","Velocity (units/s)");
                        }else {changed|=windVec(tr(Str::WindUIVelocity),z.current,"Constant local wind velocity XYZ (units/s).");boxDiagram(z);}
                        shared::endSheetPage();ImGui::EndTabItem();
                    }
                    if(ImGui::BeginTabItem(tr(Str::WindUITiming))){
            shared::beginSheetPage();
                        if(cyl){
                            changed|=windTiming(z,true);
                        } else ImGui::TextUnformatted(tr(Str::WindUIBoxConstant));
                        ImGui::Checkbox(tr(Str::WindUILiveGraph),&windLiveGraph_);windTip("Show actual recent strength of this local zone, rather than the predicted timing profile.");
                        if(windLiveGraph_)liveWindGraph(localWindHistory_[selectedWindZone_],true,settings_.worldScale);
                        else if(cyl&&z.intermittent)windTimingGraph(z,true);
                        shared::endSheetPage();ImGui::EndTabItem();
                    }
                    shared::endSheetBar();
                }
            }
            shared::endSheetPage();ImGui::EndTabItem();
        }
        shared::endSheetBar();
    }
    // Keep the native capacity invariant even when a global contribution is enabled last.
    int active=0;for(bool b:settings_.windEnabled)if(b)++active;
    for(auto& item:settings_.localWind)if(item.enabled){if(active>=wind::Field::Capacity){item.enabled=false;changed=true;}else ++active;}
    ImGui::Separator();
    ImGui::Checkbox(tr(Str::ViewWindVector),&settings_.drawWindVector);windTip("Show the wind pennant and wind direction visualization.");
    if(ImGui::Checkbox(tr(Str::WindUIFreeze),&settings_.freezeWind))windPreviewRefresh_=true;windTip("Freeze the wind field in its current temporal state.");
    ImGui::TextDisabled(tr(Str::WindUIForecastHint));
    if(doc().particles.windPreviewLimited())ImGui::TextColored({1,.55f,.25f,1},tr(Str::WindUILimit));
    wind::Vec pennant(settings_.windFlagPos[0],settings_.windFlagPos[1],settings_.windFlagPos[2]);
    if(windVec(tr(Str::WindUIPennant),pennant,"Position of pennant pole base (world units).")){settings_.windFlagPos[0]=pennant.x;settings_.windFlagPos[1]=pennant.y;settings_.windFlagPos[2]=pennant.z;}
    if(ImGui::Button(tr(Str::WindUIResetPennant)))for(float& v:settings_.windFlagPos)v=0;
    windSpin(tr(Str::WindUIGravity),&settings_.windGravity,10,-10000,10000,"%.1f","Environmental gravity for the pennant, units/s².");
    ImGui::TextDisabled(tr(Str::WindUIDragPennant));
    if(changed){windFieldDirty_=true;windPreviewRefresh_=true;}
    if(windPreviewRefresh_){previewDirty_=true;windPreviewRefresh_=false;}
    } // scrollable contents
    ImGui::EndChild();
    ImGui::Separator();
    accept=ImGui::Button(tr(Str::MsgOk),ImVec2(120,0));
    ImGui::SameLine();
    cancel=ImGui::Button(tr(Str::MsgCancel),ImVec2(120,0));
    }
    ImGui::End();
    if(!keepOpen||cancel)closeWindDialog(false);
    else if(accept)closeWindDialog(true);
}

void App::closeWindDialog(bool accept) {
    if(!windDialogOpen_)return;
    if(!accept){
        // The window is modeless: only roll back wind properties, never an
        // unrelated room, renderer, theme or View-menu change made meanwhile.
        const auto& before=windSettingsBefore_;
        for(int i=0;i<3;++i){
            settings_.windEnabled[i]=before.windEnabled[i];
            settings_.globalWind[i]=before.globalWind[i];
            settings_.windFlagPos[i]=before.windFlagPos[i];
        }
        settings_.localWind=before.localWind;
        settings_.freezeWind=before.freezeWind;
        settings_.windGravity=before.windGravity;
        settings_.drawWindVector=before.drawWindVector;
        selectedWindZone_=windSelectionBefore_;
        windLiveGraph_=windLiveGraphBefore_;
        windFieldDirty_=true;previewDirty_=true;windPreviewRefresh_=false;
    }
    windDialogOpen_=false;
    editWindZones_=false;
    windDragZone_=windDragHandle_=-1;
    if(windDragChanged_)previewDirty_=true;
    windDragChanged_=false;
    if(!accept)focusWindZonePending_=-1;
}

void App::drawPickerDialog() {
    // Auswahl aus dem Bestand: Shader, Modelle, Klaenge, Effekte.
    //
    // Wie "Choose Shaders" im Original (Dialog 184): Mehrfachauswahl (Strg-
    // und Umschalt-Klick), "Textures..." waehlt ein Bild direkt aus gfx/, und
    // "Preview" zeigt das Bild des gewaehlten Shaders. Beide Knoepfe waren
    // bei uns vorher nur gesperrte Attrappen. Doppelklick uebernimmt einen
    // Eintrag sofort.
    if (showPicker_) {
        ImGui::OpenPopup("###picker");
        showPicker_ = false;
        pickerChosen_.clear();
        pickerAnchor_ = -1;
        pickerPreview_ = false;
    }

    const bool terrainPicker = pickerTarget_ == &terrainPickerResult_;
    const Str title = terrainPicker ? Str::TerrainChooseMaterial :
        (pickerKind_ == PickerKind::Shaders ? Str::DialogChooseShaders : Str::FieldAddEntry);
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(em * 40.0f, em * 30.0f), ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints(ImVec2(em * 26.0f, em * 18.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::BeginPopupModal((std::string(tr(title)) + "###picker").c_str(), nullptr,
                                ImGuiWindowFlags_None)) {
        return;
    }
    if (!pickerTarget_) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }

    const std::vector<std::string>& entries =
        terrainPicker ? terrainPickerEntries_
        : pickerKind_ == PickerKind::Models    ? assets_.models
        : pickerKind_ == PickerKind::Sounds  ? assets_.sounds
        : pickerKind_ == PickerKind::Effects ? assets_.effects
                                             : assets_.shaders;
    if (settings_.gamePath.empty()) ImGui::TextDisabled("%s", tr(Str::ChooseNoGamePath));

    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputTextWithHint("##filter", tr(Str::ChooseFilter), pickerFilter_,
                                 sizeof(pickerFilter_))) {
        pickerChosen_.clear();
        pickerAnchor_ = -1;
    }

    // Suche ohne Gross-/Kleinschreibung: Shadernamen sind in der Engine
    // unabhaengig davon (R_FindShader vergleicht ohne).
    const auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string needle = lower(pickerFilter_);
    std::vector<const std::string*> shown;
    for (const auto& entry : entries) {
        if (needle.empty() || lower(entry).find(needle) != std::string::npos) shown.push_back(&entry);
        if (shown.size() >= 5000) break;
    }

    const auto take = [this, terrainPicker](const std::string& name) {
        if (terrainPicker) {
            terrainPickerResult_.assign(1, name);
            return;
        }
        // Doppelte vermeiden: zweimal derselbe Shader verdoppelt nur die
        // Wahrscheinlichkeit, mit der die Engine ihn waehlt.
        if (std::find(pickerTarget_->begin(), pickerTarget_->end(), name) == pickerTarget_->end()) {
            pickerTarget_->push_back(name);
        }
    };
    bool close = false;
    bool added = false;

    const float sideWidth = em * 9.0f;
    ImGui::BeginChild("pickerlist", ImVec2(-sideWidth, -ImGui::GetFrameHeightWithSpacing() * 1.2f),
                      ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()));
    while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const bool chosen = pickerChosen_.count(i) != 0;
            ImGui::PushID(i);
            if (ImGui::Selectable(shown[static_cast<size_t>(i)]->c_str(), chosen,
                                  ImGuiSelectableFlags_AllowDoubleClick)) {
                const ImGuiIO& io = ImGui::GetIO();
                if (!terrainPicker && io.KeyShift && pickerAnchor_ >= 0) {
                    pickerChosen_.clear();
                    for (int k = std::min(pickerAnchor_, i); k <= std::max(pickerAnchor_, i); ++k) {
                        pickerChosen_.insert(k);
                    }
                } else if (!terrainPicker && io.KeyCtrl) {
                    if (chosen) pickerChosen_.erase(i); else pickerChosen_.insert(i);
                    pickerAnchor_ = i;
                } else {
                    pickerChosen_.clear();
                    pickerChosen_.insert(i);
                    pickerAnchor_ = i;
                }
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    take(*shown[static_cast<size_t>(i)]);
                    added = true;
                    close = true;
                }
            }
            ImGui::PopID();
        }
    }
    if (shown.empty() && !settings_.gamePath.empty()) ImGui::TextDisabled("%s", tr(Str::ChooseNoneFound));
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginGroup();
    const float buttonWidth = sideWidth - ImGui::GetStyle().ItemSpacing.x;
    ImGui::BeginDisabled(pickerChosen_.empty());
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(buttonWidth, 0))) {
        // In der Reihenfolge der Liste, wie das Original (alphabetisch).
        for (int i : pickerChosen_) {
            if (i >= 0 && i < static_cast<int>(shown.size())) take(*shown[static_cast<size_t>(i)]);
        }
        added = true;
        close = true;
    }
    ImGui::EndDisabled();
    if (ImGui::Button(tr(Str::MsgCancel), ImVec2(buttonWidth, 0))) close = true;

    if (pickerKind_ == PickerKind::Shaders) {
        ImGui::Spacing();
        // Ein Bild direkt statt eines Shaders: die Engine nimmt auch einen
        // Bildpfad als Shadernamen (R_FindShader baut dann einen Ersatz-
        // shader daraus).
        if (ImGui::Button(tr(Str::ChooseTextures), ImVec2(buttonWidth, 0)) && fileDialog_) {
            const std::string start = settings_.gamePath.empty() ? std::string()
                                                                 : settings_.gamePath + "/gfx";
            const std::string picked = fileDialog_(
                false, "Image Files (*.tga; *.png; *.jpg)\0*.tga;*.png;*.jpg;*.jpeg\0All files\0*.*\0",
                start.c_str());
            if (!picked.empty()) {
                std::string relative = toGameRelative(picked);
                if (relative.empty()) {
                    // Ausserhalb des Spielpfads findet die Engine das Bild nie
                    // (das Original speicherte dann einen absoluten Pfad).
                    diag::warn("texture outside game path: " + picked);
                } else {
                    const size_t dot = relative.find_last_of('.');
                    if (dot != std::string::npos && relative.find('/', dot) == std::string::npos) {
                        relative.resize(dot);
                    }
                    take(relative);
                    added = true;
                    close = true;
                }
            }
        }
        const bool canPreview = !pickerChosen_.empty();
        ImGui::BeginDisabled(!canPreview);
        if (ImGui::Button(tr(Str::ChoosePreview), ImVec2(buttonWidth, 0))) pickerPreview_ = !pickerPreview_;
        ImGui::EndDisabled();
        if (pickerPreview_ && canPreview && renderer_) {
            const int first = *pickerChosen_.begin();
            if (first < static_cast<int>(shown.size())) {
                const render::TextureId texture =
                    textureFor(renderer_, *shown[static_cast<size_t>(first)], 0.0f);
                if (texture != render::kNoTexture) {
                    ImGui::Image(toImTexture(texture), ImVec2(buttonWidth, buttonWidth));
                }
            }
        }
    }
    ImGui::EndGroup();

    ImGui::TextDisabled(tr(Str::ChooseCount), static_cast<int>(shown.size()),
                        static_cast<int>(entries.size()));

    if (added && !terrainPicker) {
        doc().dirty = true;
        refreshDiagnostics();
        fieldEditOpen_ = true;
        previewDirty_ = true;
    }
    if (close) {
        pickerTarget_ = nullptr;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::drawSunDialog() {
    static layout::Settings before;
    if(showSunDialog_) {before=settings_; ImGui::OpenPopup("###sun"); showSunDialog_=false;}
    if(!ImGui::BeginPopupModal((std::string(tr(Str::DialogSun))+"###sun").c_str(),nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    bool changed=false;
    auto slider=[&](const char* label,float& value,float lo,float hi,const char* format,float step,const char* tip) {
        ImGui::SetNextItemWidth(250);
        changed|=shared::sliderFloatFinite(label,&value,lo,hi,format,0,step);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",tip);
    };
    auto bodyPage=[&](int index,bool moon) {
        auto& b=settings_.celestial[index];
        if(ImGui::Checkbox(moon?"Moonlight":"Sunlight",&b.enabled)) {b.hidden=!b.enabled;changed=true;}
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Enable this body's illumination and appearance.");
        ImGui::SameLine();
        ImGui::BeginDisabled(!b.enabled);
        changed|=ImGui::Checkbox(moon?"Hide moon":"Hide sun",&b.hidden);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Hide the disc and its glow. Illumination and eclipse geometry remain active.");
        ImGui::EndDisabled();
        slider(tr(Str::SunElevation),b.elevation,-30,90,"%.1f°",0.5f,"Angle above the world horizon; negative angles set below it.");
        slider(tr(Str::SunAzimuth),b.compass,-180,180,"%.1f°",1,"Compass direction; retained even at the zenith.");
        slider("Size",b.size,0.1f,45,"%.2f°",0.1f,"Apparent angular diameter, in degrees.");
        slider("Brightness",b.brightness,0,4,"%.2f",0.05f,"Intensity of the disc, its light and reflections.");
        ImGui::SetNextItemWidth(250);
        changed|=ImGui::ColorEdit3("Color",b.colour,ImGuiColorEditFlags_NoAlpha);
        slider("Glow",b.glow,0,2,"%.2f",0.05f,"Strength of the diffuse halo around the body.");
        slider("Gaussian Blur",b.blur,0,1,"%.2f",0.01f,"Gaussian edge softness relative to the radius; continuous per-pixel falloff.");
        if(moon) {
            slider("Phase",b.phase,0,360,"%.0f°",1,"0/360 new, 90 first quarter, 180 full, 270 last quarter.");
            ImGui::Text("Illuminated: %.0f%%",100*scene::moonIlluminatedFraction(b.phase));
        }
        const auto visibility=scene::celestialVisibility(settings_.celestial);
        ImGui::Text("Unobscured disc: %.1f%%",visibility[index]*100);
        ImGui::Dummy(ImVec2(425,1));
    };
    if(shared::beginSheetBar("celestial")) {
        if(ImGui::BeginTabItem("Suns")) {
            shared::beginSheetPage();
            if(shared::beginSheetBar("sunBodies")) {
                if(ImGui::BeginTabItem("Sun 1")) {shared::beginSheetPage();bodyPage(1,false);shared::endSheetPage();ImGui::EndTabItem();}
                if(ImGui::BeginTabItem("Sun 2")) {shared::beginSheetPage();bodyPage(0,false);shared::endSheetPage();ImGui::EndTabItem();}
                shared::endSheetBar();
            }
            shared::endSheetPage();ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Sky")) {
            shared::beginSheetPage();
            slider(tr(Str::SunAmbient),settings_.sunAmbient,0,1,"%.2f",0.01f,"Shared base illumination, applied once regardless of the number of lights.");
            ImGui::TextWrapped("Sky brightness transitions through twilight as the suns set.");
            ImGui::Dummy(ImVec2(425,1));shared::endSheetPage();ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Moons")) {
            shared::beginSheetPage();
            if(shared::beginSheetBar("moonBodies")) {
                const char* names[]={"Moon 1","Moon 2","Moon 3"};
                for(int i=0;i<3;++i) if(ImGui::BeginTabItem(names[i])) {
                    shared::beginSheetPage();bodyPage(4-i,true);shared::endSheetPage();ImGui::EndTabItem();
                }
                shared::endSheetBar();
            }
            shared::endSheetPage();ImGui::EndTabItem();
        }
        shared::endSheetBar();
    }
    if(changed) {for(auto& b:settings_.celestial) scene::normalizeCelestial(b);terrainLightingDirty_=true;}
    ImGui::Separator();
    if(ImGui::Button(tr(Str::MsgOk),ImVec2(120,0))) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    if(ImGui::Button(tr(Str::MsgCancel),ImVec2(120,0))) {
        settings_.celestial=before.celestial;settings_.sunAmbient=before.sunAmbient;
        terrainLightingDirty_=true;ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::drawTerrainDialog() {
    if (showTerrainDialog_) {
        showTerrainDialog_ = false;
        terrainBackup_ = settings_;
        terrainDialogOpen_ = true;
        terrainCameraBackup_ = camera_;
        surfaceDraft_ = settings_.surface;
        terrainDraft_.width = settings_.terrainWidth;
        terrainDraft_.length = settings_.terrainLength;
        terrainDraft_.elevation = settings_.terrainElevation;
        terrainDraft_.spacing = settings_.terrainSpacing;
        terrainDraftWire_ = settings_.terrainWireframe;
        terrainDraftColourOverride_ = settings_.terrainColourOverride;
        for (int k = 0; k < 3; ++k) terrainDraftColour_[k] = settings_.terrainColour[k];
        std::snprintf(terrainDraftMaterial_, sizeof(terrainDraftMaterial_), "%s",
                      settings_.terrainMaterial.c_str());
        if (!terrainDraftColourOverride_) {
            const auto c = terrainDraftMaterial_[0] ? 0xFFFFFFFFu :
                environment::baseColour(surfaceDraft_.material);
            for (int k=0;k<3;++k) terrainDraftColour_[k]=float((c>>(8*k))&255u)/255.0f;
        }
        terrainInvalid_ = false;
        if (renderer_ && renderer_->supportsTerrain()) selectPreviewEnvironment(3);
        ImGui::OpenPopup("###terrain");
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(550.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::BeginPopupModal(
            (std::string(tr(Str::TerrainProperties)) + "###terrain").c_str(), nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {
        if (terrainDialogOpen_) closeTerrainDialog(false);
        return;
    }
    using namespace environment;
    const auto resetColour = [&]() {
        const auto c = terrainDraftMaterial_[0] ? 0xFFFFFFFFu : baseColour(surfaceDraft_.material);
        for (int k=0;k<3;++k) terrainDraftColour_[k]=float((c>>(8*k))&255u)/255.0f;
        terrainDraftColourOverride_ = false;
    };
    const auto selectPreset = [&](Material material) {
        surfaceDraft_.material = material;
        terrainDraftMaterial_[0] = '\0'; // selecting a preset intentionally resets prior override
        normalize(surfaceDraft_);
        resetColour();
    };
    bool isLiquid = liquid(surfaceDraft_.material);
    if (ImGui::RadioButton(tr(Str::EnvTerrain), !isLiquid) && isLiquid)
        selectPreset(Material::Custom);
    ImGui::SameLine();
    if (ImGui::RadioButton(tr(Str::EnvLiquidSky), isLiquid) && !isLiquid)
        selectPreset(Material::Water);
    isLiquid = liquid(surfaceDraft_.material);
    const Str materialLabels[] = {Str::EnvCustom, Str::TextureDirt, Str::EnvGrass,
        Str::TextureIce, Str::EnvRock, Str::TextureSand, Str::TextureSnow,
        Str::EnvWater, Str::EnvLava, Str::EnvAcid, Str::EnvSludge, Str::EnvSewage};
    if (ImGui::BeginCombo(tr(Str::EnvPreset), tr(materialLabels[int(surfaceDraft_.material)]))) {
        for(int i = isLiquid ? int(Material::Water) : 0;
            i <= (isLiquid ? int(Material::Sewage) : int(Material::Snow)); ++i) {
            if (ImGui::Selectable(tr(materialLabels[i]), int(surfaceDraft_.material) == i)) {
                selectPreset(static_cast<Material>(i));
            }
        }
        ImGui::EndCombo();
    }
    if (isLiquid) {
        const Str shapes[] = {Str::EnvOcean, Str::EnvLake, Str::EnvPool, Str::EnvRiver, Str::EnvStream, Str::EnvFall};
        int shape = int(surfaceDraft_.shape)-1;
        const char* labels[6];
        for (int i=0;i<6;++i) labels[i]=tr(shapes[i]);
        if (ImGui::Combo(tr(Str::EnvType), &shape, labels, 6)) {
            surfaceDraft_.shape = static_cast<Shape>(shape+1);
            surfaceDraft_.motion = defaultMotion(surfaceDraft_.shape);
        }
    }
    if (shared::beginSheetBar("###surfaceTabs")) {
        if (ImGui::BeginTabItem(tr(Str::EnvGeometry))) {
            shared::beginSheetPage();
            ImGui::InputFloat(tr(Str::TerrainWidth), &terrainDraft_.width);
            ImGui::InputFloat(tr(Str::TerrainLength), &terrainDraft_.length);
            ImGui::InputFloat(tr(Str::TerrainElevation), &terrainDraft_.elevation);
            ImGui::InputFloat(tr(Str::TerrainSpacing), &terrainDraft_.spacing);
            ImGui::Checkbox(tr(Str::TerrainWire), &terrainDraftWire_);
            shared::endSheetPage();ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr(Str::EnvAppearance))) {
            shared::beginSheetPage();
            if (ImGui::InputText(tr(Str::TerrainMaterial), terrainDraftMaterial_, sizeof(terrainDraftMaterial_))) resetColour();
            if (ImGui::Button(tr(Str::TerrainBrowse))) {
                terrainPickerResult_.clear();
                terrainPickerEntries_ = assets_.shaders;
                terrainPickerEntries_.insert(terrainPickerEntries_.end(), assets_.textures.begin(), assets_.textures.end());
                std::sort(terrainPickerEntries_.begin(), terrainPickerEntries_.end());
                terrainPickerEntries_.erase(std::unique(terrainPickerEntries_.begin(), terrainPickerEntries_.end()),
                                            terrainPickerEntries_.end());
                pickerFilter_[0] = '\0';
                pickerTarget_ = &terrainPickerResult_;
                pickerKind_ = PickerKind::Shaders;
                showPicker_ = true;
            }
            ImGui::SameLine();
            if (ImGui::Button(tr(Str::TerrainClearMaterial))) { terrainDraftMaterial_[0] = '\0'; resetColour(); }
            // Nested picker opens and draws at the parent modal's popup level.
            if (pickerTarget_ == &terrainPickerResult_) {
                drawPickerDialog();
                if (!terrainPickerResult_.empty()) {
                    std::snprintf(terrainDraftMaterial_, sizeof(terrainDraftMaterial_), "%s",
                                  terrainPickerResult_.front().c_str());
                    terrainPickerResult_.clear();
                    resetColour();
                }
            }
            if (ImGui::ColorEdit3(tr(Str::TerrainColour), terrainDraftColour_,
                                  ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_Uint8 |
                                  ImGuiColorEditFlags_NoPicker | ImGuiColorEditFlags_NoSmallPreview))
                terrainDraftColourOverride_ = true;
            ImGui::SameLine();
            if (ImGui::ColorButton("##surfaceColourPicker",
                    ImVec4(terrainDraftColour_[0],terrainDraftColour_[1],terrainDraftColour_[2],1))) {
                for (int k=0;k<3;++k)
                    terrainPickerOriginal_[k]=terrainPickerColour_[k]=terrainDraftColour_[k];
                ImGui::OpenPopup("###surfaceColour");
            }
            if (ImGui::BeginPopupModal((std::string(tr(Str::TerrainColour))+"###surfaceColour").c_str(),
                                       nullptr,ImGuiWindowFlags_AlwaysAutoResize)) {
                shared::colorPicker3WithOriginal("##picker", terrainPickerColour_, terrainPickerOriginal_);
                if (ImGui::Button(tr(Str::MsgOk))) {
                    for (int k=0;k<3;++k) terrainDraftColour_[k]=terrainPickerColour_[k];
                    terrainDraftColourOverride_ = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button(tr(Str::MsgCancel))) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            shared::endSheetPage();ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr(Str::EnvDynamics))) {
            shared::beginSheetPage();
            const Str motions[] = {Str::EnvStill, Str::EnvRipples, Str::EnvOpenOcean, Str::EnvShore, Str::EnvFlow, Str::EnvFalling};
            if (ImGui::BeginCombo(tr(Str::EnvMotion), tr(motions[int(surfaceDraft_.motion)]))) {
                for (int i=0;i<6;++i) {
                    const auto motion = static_cast<Motion>(i);
                    if (motionAllowed(surfaceDraft_.shape, motion) &&
                        ImGui::Selectable(tr(motions[i]), surfaceDraft_.motion == motion))
                        surfaceDraft_.motion = motion;
                }
                ImGui::EndCombo();
            }
            if (seaStateApplies(surfaceDraft_)) {
                const char* labels[] = {tr(Str::EnvSea0),tr(Str::EnvSea1),tr(Str::EnvSea2),tr(Str::EnvSea3),
                    tr(Str::EnvSea4),tr(Str::EnvSea5),tr(Str::EnvSea6),tr(Str::EnvSea7),tr(Str::EnvSea8),tr(Str::EnvSea9)};
                ImGui::Combo(tr(Str::EnvSeaState), &surfaceDraft_.seaState, labels, 10);
                const auto& reference = seaState(surfaceDraft_.seaState);
                ImGui::Text(tr(Str::EnvWaveHeight), reference.wavesM);
                const float units = unitsPerKnot(settings_.worldScale);
                ImGui::TextUnformatted(tr(Str::EnvWindRef));
                if (reference.windMaxKnots < 0)
                    ImGui::Text(">= %.0f kt (>= %.1f units/s)", reference.windMinKnots, reference.windMinKnots*units);
                else
                    ImGui::Text("%.1f - %.1f kt (%.1f - %.1f units/s)", reference.windMinKnots,
                        reference.windMaxKnots, reference.windMinKnots*units, reference.windMaxKnots*units);
                const auto velocity = windField_.velocity();
                const float gameSpeed = std::hypot(velocity.x, velocity.y);
                const float knots = gameSpeed/units;
                ImGui::TextUnformatted(tr(Str::EnvWindCurrent));
                const auto match = windAgreement(knots, reference);
                const ImVec4 colour = match == Match::Green ? ImVec4(.25f,.85f,.35f,1) :
                    match == Match::Amber ? ImVec4(1,.72f,.18f,1) : ImVec4(1,.35f,.35f,1);
                ImGui::TextColored(colour, "%.1f kt (%.1f units/s) - %s", knots, gameSpeed,
                    tr(match == Match::Green ? Str::EnvWindGreen : match == Match::Amber ? Str::EnvWindAmber : Str::EnvWindRed));
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x+470.0f);
                ImGui::TextDisabled("%s", tr(Str::EnvWindNote));
                ImGui::PopTextWrapPos();
            }
            shared::endSheetPage();ImGui::EndTabItem();
        }
        shared::endSheetBar();
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x+470.0f);
    ImGui::TextDisabled("%s",tr(Str::EnvPhaseNote));
    ImGui::PopTextWrapPos();
    if (!renderer_ || !renderer_->supportsTerrain())
        ImGui::TextUnformatted(tr(Str::TerrainGLOnly));
    // Apply each valid draft immediately to the editor preview. The backup
    // retains the original authored state until OK; Cancel restores it.
    const bool changedGeometry = terrainMesh_.vertices.empty() ||
        settings_.terrainWidth != terrainDraft_.width ||
        settings_.terrainLength != terrainDraft_.length ||
        settings_.terrainElevation != terrainDraft_.elevation ||
        settings_.terrainSpacing != terrainDraft_.spacing;
    const bool bounds = std::isfinite(terrainDraft_.width) && std::isfinite(terrainDraft_.length) &&
        std::isfinite(terrainDraft_.spacing) && std::isfinite(terrainDraft_.elevation) &&
        terrainDraft_.width > 0 && terrainDraft_.width <= 65536.0f &&
        terrainDraft_.length > 0 && terrainDraft_.length <= 65536.0f &&
        terrainDraft_.spacing >= .01f && terrainDraft_.spacing <= 65536.0f &&
        std::fabs(terrainDraft_.elevation) <= 65536.0f;
    terrainInvalid_ = !bounds || (bounds &&
        (std::ceil(double(terrainDraft_.width)/terrainDraft_.spacing)+1) *
        (std::ceil(double(terrainDraft_.length)/terrainDraft_.spacing)+1) > scene::kMaxTerrainVertices);
    if (!terrainInvalid_) {
        if (changedGeometry) {
            auto mesh = scene::buildTerrain(terrainDraft_);
            terrainInvalid_ = mesh.vertices.empty();
            if (!terrainInvalid_) {
                terrainMesh_ = std::move(mesh);
                ++terrainRevision_;
            }
        }
        if (!terrainInvalid_) {
            bool changed = changedGeometry || settings_.surface.material != surfaceDraft_.material ||
                settings_.surface.shape != surfaceDraft_.shape || settings_.surface.motion != surfaceDraft_.motion ||
                settings_.surface.seaState != surfaceDraft_.seaState ||
                settings_.terrainWireframe != terrainDraftWire_ ||
                settings_.terrainMaterial != terrainDraftMaterial_ ||
                settings_.terrainColourOverride != terrainDraftColourOverride_;
            for (int k=0;k<3;++k) changed |= settings_.terrainColour[k] != terrainDraftColour_[k];
            if (changed) {
                if (settings_.terrainElevation != terrainDraft_.elevation) previewDirty_ = true;
                settings_.surface = surfaceDraft_;
                settings_.terrainWidth = terrainDraft_.width;
                settings_.terrainLength = terrainDraft_.length;
                settings_.terrainElevation = terrainDraft_.elevation;
                settings_.terrainSpacing = terrainDraft_.spacing;
                settings_.terrainWireframe = terrainDraftWire_;
                settings_.terrainMaterial = terrainDraftMaterial_;
                settings_.terrainColourOverride = terrainDraftColourOverride_;
                for (int k=0;k<3;++k) settings_.terrainColour[k] = terrainDraftColour_[k];
                geometryDirty_ = true;
            }
        }
    }
    if (terrainInvalid_) ImGui::TextUnformatted(tr(Str::TerrainInvalid));
    ImGui::BeginDisabled(terrainInvalid_ || settings_.roomStyle != 3 ||
                         !renderer_ || !renderer_->supportsTerrain());
    if (ImGui::Button(tr(Str::TerrainFit))) fitTerrainPending_ = true;
    ImGui::EndDisabled();
    ImGui::Separator();
    ImGui::BeginDisabled(terrainInvalid_);
    if (ImGui::Button(tr(Str::MsgOk))) {
        closeTerrainDialog(true);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(tr(Str::MsgCancel))) {
        closeTerrainDialog(false);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void App::closeTerrainDialog(bool accept) {
    if (!terrainDialogOpen_) return;
    terrainDialogOpen_ = false;
    if (!accept) {
        settings_.surface = terrainBackup_.surface;
        settings_.terrainWidth = terrainBackup_.terrainWidth;
        settings_.terrainLength = terrainBackup_.terrainLength;
        settings_.terrainElevation = terrainBackup_.terrainElevation;
        settings_.terrainSpacing = terrainBackup_.terrainSpacing;
        settings_.terrainWireframe = terrainBackup_.terrainWireframe;
        settings_.terrainMaterial = terrainBackup_.terrainMaterial;
        settings_.terrainColourOverride = terrainBackup_.terrainColourOverride;
        for (int k=0;k<3;++k) settings_.terrainColour[k] = terrainBackup_.terrainColour[k];
        terrainMesh_ = {};
        camera_ = terrainCameraBackup_;
        fitTerrainPending_ = false;
        geometryDirty_ = terrainLightingDirty_ = gridDirty_ = previewDirty_ = true;
    }
    // Keep visibility separate from selection. The preview was temporary
    // when the environment was initially hidden.
    selectPreviewEnvironment(terrainBackup_.roomStyle);
}

void App::drawDriverInfoDialog() {
    if (showDriverInfoDialog_) {
        ImGui::OpenPopup("###driverinfo");
        showDriverInfoDialog_ = false;
    }
    // Eine Mindestbreite. AlwaysAutoResize richtet sich rein nach dem Inhalt,
    // und bei kurzen Angaben ergibt das ein Fenster, das schmaler ist als sein
    // eigener Titel.
    ImGui::SetNextWindowSizeConstraints(ImVec2(520.0f, 0.0f),
                                        ImVec2(FLT_MAX, FLT_MAX));
    if (!ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogDriverInfo)) + "###driverinfo").c_str(),
            nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    // Die Angaben stehen schon im Ablaufprotokoll — hier nur sichtbar
    // gemacht. Bei einem Fehlerbericht ist das die erste Frage.
    if (ImGui::BeginTable("driver", 2,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
        auto row = [](const char* name, const std::string& value) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(name);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(value.empty() ? "-" : value.c_str());
        };
        // Die Angaben stammen aus der Erkundung beim Start; sie stehen auch
        // im Ablaufprotokoll. Beide Schnittstellen werden gezeigt, nicht nur
        // die benutzte — bei einem Fehlerbericht ist gerade interessant,
        // warum die andere nicht ging.
        if (probes_.empty()) {
            // Sagen, dass nichts da ist, statt eine leere Tabelle zu zeigen.
            // Ein leeres Fenster liest sich als Fehler des Programms; eine
            // Zeile mit Begruendung nicht.
            row(tr(Str::DialogDriverInfo), tr(Str::DriverInfoNone));
        }
        for (const auto& probe : probes_) {
            const bool active = probe.backend == activeBackend_;
            row(render::backendName(probe.backend),
                probe.available
                    ? probe.adapter + " (" + probe.version + ")" +
                          (active ? "  <-" : "")
                    : probe.failure);
        }
        ImGui::EndTable();
    }

    ImGui::Separator();
    if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void App::noteChangelogOnStart(bool settingsExisted) {
    if (changelog::showAfterStart(settingsExisted, settings_.lastChangelogRevision, kRevision)) {
        showChangelog_ = true;
        diag::info("changelog: updated from rev" + std::to_string(settings_.lastChangelogRevision) +
                   ", showing what is new");
    }
    settings_.lastChangelogRevision = kRevision;
}

void App::drawChangelogWindow() {
    // Was in jeder Fassung neu ist — in der eingestellten Sprache. Wechselt
    // man die Sprache bei offenem Fenster, wechselt der Text mit.
    if (!showChangelog_) return;
    const float em = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(em * 40.0f, em * 28.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(em * 20.0f, em * 10.0f), ImVec2(FLT_MAX, FLT_MAX));
    if (ImGui::Begin((std::string(tr(Str::DialogChangelog)) + "###changelog").c_str(), &showChangelog_)) {
        const i18n::Language language = i18n::currentLanguage();
        const auto& alle = changelog::entries();
        changelogDrawnLanguage_ = language;
        changelogDrawnFirst_.clear();
        for (size_t i = 0; i < alle.size(); ++i) {
            const auto& e = alle[i];
            std::string kopf = "rev" + std::to_string(e.revision) + "   " + e.date;
            if (e.revision == kRevision) kopf += "   (" + std::string(tr(Str::ChangelogThisVersion)) + ")";
            kopf += "###rev" + std::to_string(e.revision);
            // Die laufende Fassung aufgeklappt, die aelteren zu.
            ImGui::SetNextItemOpen(i == 0, ImGuiCond_Appearing);
            if (ImGui::CollapsingHeader(kopf.c_str())) {
                ImGui::PushTextWrapPos(0.0f);
                for (const std::string& punkt : changelog::points(e, language)) {
                    if (changelogDrawnFirst_.empty()) changelogDrawnFirst_ = punkt;
                    ImGui::Bullet();
                    ImGui::TextUnformatted(punkt.c_str());
                }
                ImGui::PopTextWrapPos();
                ImGui::Spacing();
            }
        }
    }
    ImGui::End();
}

void App::drawDialogs() {
    // "Jetzt neu starten" im Update-Fenster: erst regulaer beenden (mit der
    // Frage nach ungespeicherten Aenderungen), dann startet main die neue .exe.
    if (updater::drawWindow()) {
        restartForUpdate_ = true;
        requestQuit();
    }
    drawSaveChangesDialog();
    drawConfirmDialog();
    drawNoticeDialog();

    drawDriverInfoDialog();
    drawChangelogWindow();
    drawSunDialog();
    drawTerrainDialog();
    drawSpriteSheetDialog();
    drawWindDialog();
    if (pickerTarget_ != &terrainPickerResult_) drawPickerDialog();
    drawGamePathDialog();
    drawPlaybackDialog();
    drawNewSegmentDialog();
    drawSpawnOriginDialog();
    drawColourDialogs();

    if (showRendererDialog_) {
        ImGui::OpenPopup("###renderer");
        showRendererDialog_ = false;
    }
    // "Sichtbarer Titel###feste Kennung": ImGui leitet die Kennung eines
    // Fensters sonst aus dem Titel ab. Uebersetzt man den, gilt das Fenster
    // als ein anderes und verliert Groesse, Lage und Bildlauf.
    if (ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogRenderer)) + "###renderer").c_str(),
            nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(tr(Str::MsgRendererRestart));
        ImGui::Separator();
        if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) {
            settings_.rendererCode = render::backendCode(rendererTarget_);
            rendererChangePending_ = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(tr(Str::MsgCancel), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (showAboutDialog_) {
        ImGui::OpenPopup("###about");
        showAboutDialog_ = false;
    }
    if (ImGui::BeginPopupModal(
            (std::string(tr(Str::DialogAbout)) + "###about").c_str(), nullptr,
            ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(
            (std::string("EffectsEd ") + versionWithRevision()).c_str());
        ImGui::TextDisabled("%s", tr(Str::AboutTagline));
        // Woher die Vorlage stammt — das Original nennt seine Autoren auch.
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
        ImGui::TextDisabled("%s", tr(Str::AboutOriginal));
        ImGui::PopTextWrapPos();
        ImGui::Separator();
        ImGui::TextDisabled("%s: %s", tr(Str::AboutSettings),
                            paths::configDir().c_str());
        ImGui::Separator();
        if (ImGui::Button(tr(Str::MsgOk), ImVec2(120, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (showMessagesWindow_) {
        // Was die Pruefregeln beanstanden — zum Lesen, nicht nur zum Zaehlen.
        //
        // Ein Klick auf eine Zeile waehlt das Segment aus, um das es geht.
        // Ohne das muesste man die Meldung lesen, das Fenster schliessen und
        // die Liste danach absuchen; bei einem Effekt mit zehn Segmenten ist
        // das jedes Mal dieselbe Sucherei.
        ImGui::SetNextWindowSize(ImVec2(720, 320), ImGuiCond_FirstUseEver);
        // Eine Untergrenze. Ohne sie laesst sich das Fenster auf
        // Fingernagelgroesse ziehen, und dann ist es nicht mehr zu bedienen —
        // man sieht weder Text noch Bedienelemente, nur die Rollbalken.
        ImGui::SetNextWindowSizeConstraints(ImVec2(380.0f, 200.0f),
                                            ImVec2(FLT_MAX, FLT_MAX));
        if (ImGui::Begin((std::string(tr(Str::WindowMessages)) + "###messages").c_str(),
                         &showMessagesWindow_)) {
            const theme::Palette& palette = activeTheme(settings_).palette;
            if (doc().diagnostics.empty()) {
                ImGui::TextDisabled("%s", tr(Str::MessagesNone));
            }
            for (size_t i = 0; i < doc().diagnostics.size(); ++i) {
                const auto& d = doc().diagnostics[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::TextColored(severityColor(d.severity, palette), "%s",
                                   d.severity == Severity::Error
                                       ? tr(Str::DiagError)
                                       : tr(Str::DiagWarning));
                ImGui::SameLine();
                if (d.line > 0) {
                    ImGui::TextDisabled(tr(Str::MessagesLine), d.line);
                    ImGui::SameLine();
                }
                if (ImGui::Selectable(d.message.c_str())) {
                    // Die Meldungen der Pruefregeln tragen ihr Segment in
                    // `primitive` — so entsteht die Verbindung zur Liste.
                    const int at = d.primitive;
                    if (at >= 0 &&
                        at < static_cast<int>(doc().effect.primitives.size())) {
                        doc().selectedPrimitive = at;
                    }
                }
                ImGui::PopID();
            }
        }
        ImGui::End();
    }

    if (showLogWindow_) {
        // Das Protokollfenster gab es schon — es konnte nur nichts als
        // vorbeiziehende Zeilen. Wer wissen will, WARUM es ruckelt, muss die
        // Zeilen mit Zahlen aus demselben Bild zusammenbringen; wer einen
        // Fehler sucht, will die Warnungen allein sehen; und wer ihn melden
        // will, braucht ihn in der Zwischenablage.
        ImGui::SetNextWindowSize(ImVec2(780, 480), ImGuiCond_FirstUseEver);
        // Siehe oben: eine Untergrenze, sonst ist es kleinziehbar bis zur
        // Unbenutzbarkeit. Beim Protokoll faellt das besonders auf, weil die
        // Zeilen lang sind — bei 200 Punkten Breite steht in jeder Zeile nur
        // noch der Zeitstempel.
        ImGui::SetNextWindowSizeConstraints(ImVec2(460.0f, 240.0f),
                                            ImVec2(FLT_MAX, FLT_MAX));
        if (ImGui::Begin((std::string(tr(Str::WindowLog)) + "###log").c_str(),
                         &showLogWindow_)) {
            const theme::Palette& palette = activeTheme(settings_).palette;

            // Die Zahlen zuerst: sie beantworten \"warum ruckelt es\", und
            // darunter steht, was dabei schiefging.
            ImGui::TextDisabled(tr(Str::LogCounters), browserRedrawn_,
                                static_cast<int>(browserSlots_.size()),
                                browserDrawCalls_, browserBuildMs_,
                                browserDrawMs_);
            ImGui::TextDisabled(tr(Str::LogFile),
                                paths::startupLogPath().c_str());
            ImGui::Separator();

            ImGui::Checkbox(tr(Str::LogFollow), &logFollow_);
            ImGui::SameLine();
            ImGui::Checkbox(tr(Str::LogWarningsOnly), &logWarningsOnly_);
            ImGui::SameLine();
            if (ImGui::Button(tr(Str::LogCopy))) {
                std::string all;
                for (const auto& line : diag::lines()) {
                    all += line;
                    all += '\n';
                }
                ImGui::SetClipboardText(all.c_str());
            }
            ImGui::Separator();

            ImGui::BeginChild("##logLines", ImVec2(0, 0), false,
                              ImGuiWindowFlags_HorizontalScrollbar);
            for (const auto& line : diag::lines()) {
                // Die Stufe steht am Zeilenanfang, der Schreiber setzt sie
                // dorthin. Hier wird nur eingefaerbt, nicht neu zerlegt.
                const bool isError = line.find("ERROR") != std::string::npos;
                const bool isWarning = line.find("WARN") != std::string::npos;
                if (logWarningsOnly_ && !isError && !isWarning) continue;
                if (isError) {
                    ImGui::TextColored(toImGui(palette.error), "%s", line.c_str());
                } else if (isWarning) {
                    ImGui::TextColored(toImGui(palette.warning), "%s", line.c_str());
                } else {
                    ImGui::TextUnformatted(line.c_str());
                }
            }
            if (logFollow_ &&
                ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f) {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }
}

void App::takeScreenshot(render::Renderer* renderer, bool toClipboard) {
    std::vector<unsigned char> pixels;
    int width = 0, height = 0;
    if (!renderer || !renderer->readViewport(pixels, width, height)) {
        screenshotMessage_ = tr(Str::MsgScreenshotFailed);
        screenshotMessageUntil_ = static_cast<float>(ImGui::GetTime()) + 4.0f;
        diag::warn("screenshot: viewport read-back not available");
        return;
    }

    if (toClipboard) {
        // Die Zwischenablage braucht Win32 — der Rahmen reicht sie als
        // Rueckruf herein. Vorher schrieb dieser Menuepunkt stattdessen eine
        // Datei, obwohl er "in die Zwischenablage" hiess.
        if (clipboardImage_ && clipboardImage_(pixels, width, height)) {
            screenshotMessage_ = tr(Str::MsgScreenshotClipboard);
            screenshotMessageUntil_ = static_cast<float>(ImGui::GetTime()) + 4.0f;
            diag::info("screenshot copied to clipboard (" + std::to_string(width) + "x" +
                       std::to_string(height) + ")");
            return;
        }
        diag::warn("screenshot: clipboard not available, saving instead");
    }

    // Neben die Einstellungen, mit Zeitstempel im Namen. Ein fester Name
    // wuerde das vorige Bild ueberschreiben, und das merkt man erst, wenn es
    // zu spaet ist.
    const std::string folder = paths::configDir();
    const std::time_t now = std::time(nullptr);
    std::tm parts{};
#ifdef _WIN32
    localtime_s(&parts, &now);
#else
    parts = *std::localtime(&now);
#endif
    char stamp[64] = {};
    std::strftime(stamp, sizeof(stamp), "efxed_%Y%m%d_%H%M%S.tga", &parts);
    const std::string path = folder + "/" + stamp;

    const auto tga = image::encodeTga(pixels.data(), width, height);
    if (!paths::writeFileReplacing(path, tga.data(), tga.size())) {
        // Vorher meldete die Statuszeile "gespeichert", auch wenn nichts
        // geschrieben wurde.
        diag::warn("screenshot not written: " + path);
        return;
    }
    screenshotMessage_ = std::string(tr(Str::MsgScreenshotSaved)) + ": " + stamp;
    screenshotMessageUntil_ = static_cast<float>(ImGui::GetTime()) + 4.0f;
    diag::info("screenshot saved: " + path + " (" + std::to_string(width) + "x" +
               std::to_string(height) + ")");
}


void App::openUsersGuide() {
    // Das Handbuch steckt im Programm. Zum Anzeigen muss es als Datei
    // vorliegen — ein Browser kann nichts aus unserem Speicher lesen.
    //
    // Geschrieben wird es neben die Einstellungen, nicht in den
    // Programmordner: der liegt oft unter Programme und ist nicht
    // beschreibbar. Und nicht in den Temp-Ordner, weil Windows den
    // aufraeumt, waehrend der Browser die Datei noch offen hat.
    //
    // Jedes Mal neu schreiben, statt zu pruefen, ob sie schon da ist: bei
    // 270 KB ist das nicht messbar, und so ist nach einer neuen Fassung
    // auch das Handbuch aktuell.
    const std::string path = paths::configDir() + "/Using_EffectsEd.html";
    if (!paths::writeFileReplacing(path, help::kUsersGuide, help::kUsersGuideSize)) {
        diag::warn("could not write the manual to " + path);
        return;
    }
    diag::info("manual written: " + path);
    if (shellOpen_) shellOpen_(path);
}

}  // namespace efx::gui
