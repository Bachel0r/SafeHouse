#pragma once
#include "../../platform/shader_packs.h"
#include "../ui/shader_materials.h"

namespace cane::ui {
// The popup is independent of the scrolling package list. Selection is a draft
// until Save, so cancelling never reloads an effect in a running game.
class PackPicker {
    slyforge::packs::Library lib;
    slyforge::packs::Choice original, draft;
    bool resetMaterials = false;
    std::string error;
    bool pending = false;
    bool ready = false;
    void refresh(bool reload) {
        try {
            lib.scan();
            if (reload) original=draft=lib.selection();
            error.clear();
            ready=true;
        } catch (const std::exception& e) { error=e.what(); }
    }
public:
    void open(const std::filesystem::path& mods, const std::filesystem::path& pkg={}) {
        using namespace slyforge::packs;
        lib={};
        lib.root=mods;
        lib.resources=pkg.empty();
        ready=false;
        pending=true;
        resetMaterials=false;
        draft={};
        error.clear();
        try {
            if (!lib.resources) {
                require(plain(pkg/"binaries",true),"Missing binaries");
                auto data=read(pkg/"binaries"/"main.wasm",1048576);
                lib.stock=embedded(reinterpret_cast<const uint8_t*>(data.data()),data.size());
            }
            refresh(true);
        } catch(const std::exception& e) { error=e.what(); }
    }
    void draw() {
        using namespace slyforge::packs;
        const auto& lang=labels(l10n::current());
        std::string name=lib.resources?std::string(lang.resources)+"###resources":std::string(lang.shaders)+"###shaders";
        const char* popup=name.c_str();
        if(pending){ ImGui::OpenPopup(popup); pending=false; }
        if(!ImGui::IsPopupOpen(popup)) return;
        auto work=ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(work->GetWorkCenter(),ImGuiCond_Always,{.5f,.5f});
        ImGui::SetNextWindowSize({std::min(px(570),work->WorkSize.x-px(24)),
                                  std::min(px(lib.resources?395:720),work->WorkSize.y-px(40))});
        bool show=true;
        if(!ImGui::BeginPopupModal(popup,&show,ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoResize)) return;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{px(8),px(6)});
        ImGui::BeginChild("##options",{0,-(controlHeight()+px(10))}, ImGuiChildFlags_None, ImGuiWindowFlags_NavFlattened);
        textWrapped(lib.resources?lang.restart:lang.notice,fonts().body,color::text2);
        if(!error.empty()) textWrapped(error.c_str(),fonts().body,color::warning);
        ImGui::BeginDisabled(!ready);
        const float maxX=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
        if(button(lang.folder,Tone::Secondary,{0,px(32)},Icon::Folder)){
            try{
                std::filesystem::create_directories(lib.folder());
                require(plain(lib.folder(),true),"Folder unavailable");
                cane::openFolder(lib.folder());
            } catch(const std::exception& e) { error=e.what(); }
        }
        const auto reload=lang.refresh;
        if(ImGui::GetItemRectMax().x+px(54)+measure(fonts().body,reload).x<maxX) ImGui::SameLine();
        if(button(reload,Tone::Quiet,{0,px(32)})) refresh(false);
        // The pack list and the outer options panel scroll independently.
        // Expose the next control before the pad moves out of the list.
        bool lastPack = false;
        beginCard("##list",{0,px(166)},10,true);
        auto pick=[&](const std::string& id,const std::string& name){
            ImGui::PushID(id.empty()?"##disabled":id.c_str());
            if(ImGui::Selectable(name.c_str(),id==draft.id,0,{0,px(24)})) draft.id=id;
            if (ImGui::IsItemFocused() && GImGui->NavJustMovedToId)
                lastPack = lib.ids.empty() || id == lib.ids.back();
            ImGui::PopID();
        };
        pick("",lib.resources?lang.stock:lang.off);
        for(const auto& id:lib.ids) {
            pick(id,title(id)+(lib.stock.count(id)?std::string{}:std::string("  ·  ")+lang.local));
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s",id.c_str());
        }
        endCard();
        if (lastPack && !lib.resources) ImGui::SetScrollHereY(0.0f);
        if(!draft.id.empty() && std::find(lib.ids.begin(),lib.ids.end(),draft.id)==lib.ids.end())
            textWrapped(lang.missing,fonts().body,color::warning);
        if(!lib.resources) {
            toggleRow(lang.watch,&draft.watch);
            if (ImGui::IsItemFocused() && GImGui->NavJustMovedToId) ImGui::SetScrollHereY(0.3f);
            caption(lang.paths,color::text2);
            const char* modes[]={lang.off,lang.one,lang.two};
            ImGui::SetNextItemWidth(-1);
            ImGui::Combo("##paths",&draft.paths,modes,3);
            if (ImGui::IsItemFocused() && GImGui->NavJustMovedToId) ImGui::SetScrollHereY(0.3f);
            textWrapped(lang.scope,fonts().caption,color::text2);
            gap(6);
            if (materialRows(draft)) resetMaterials = true;
        } else textWrapped(lang.example,fonts().caption,color::text2);
        ImGui::EndDisabled();
        ImGui::EndChild();
        const bool back = !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId) &&
            (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false));
        if(button(tr("Cancel"),Tone::Quiet) || back) ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        ImGui::BeginDisabled(!ready || (!draft.id.empty() && std::find(lib.ids.begin(),lib.ids.end(),draft.id)==lib.ids.end()));
        if(button(tr("Save"),Tone::Primary)) {
            try {
                savePackChanges(lib, original, draft, resetMaterials);
                ImGui::CloseCurrentPopup();
            } catch(const std::exception& e) { error=e.what(); }
        }
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }
};
}
