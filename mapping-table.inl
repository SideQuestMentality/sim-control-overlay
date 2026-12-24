// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// All table construction happens in the modal editor, never in the HID loop.
    HWND table{};
    int sortColumn=0;
    bool ascending=true, populating=false, pendingSelection=false;
    struct Row {
        unsigned id;
        unsigned ms;
        std::array<std::wstring,5> columns;
    };
    static constexpr unsigned presets[]{0,250,500,1000,2000};
    static std::wstring millis(unsigned n) {return std::to_wstring(n)+L" ms";}
    int combo(int id) const {return int(SendDlgItemMessageW(window,id,CB_GETCURSEL,0,0));}
    bool checked(int id) const {return IsDlgButtonChecked(window,id)==BST_CHECKED;}
    void enable(int id,bool active) {EnableWindow(GetDlgItem(window,id),active);}
    void display(int id,const std::wstring& s) {SetDlgItemTextW(window,id,s.c_str());}
    void presetFor(int id,unsigned value) {
        unsigned index=0;
        while(index<std::size(presets) && presets[index]!=value) ++index;
        SendDlgItemMessageW(window,id,CB_SETCURSEL,index,0);
    }
    bool readMs(int id,unsigned& value) {
        BOOL ok{};
        value=GetDlgItemInt(window,id,&ok,FALSE);
        if(ok && value<=10000) return true;
        prompt(L"Enter a delay from 0 to 10000 ms.");
        SetFocus(GetDlgItem(window,id));
        return false;
    }
    void showDefaults() {
        const int target=combo(620);
        const auto& t=app.timing;
        auto description=[&](int h) {
            return millis(t.effective(h))+(t.side[h]==ReleaseDefaults::inherit ? L" (global)" : L"");
        };
        display(640,L"Global   "+millis(t.shared)+L"      /      Left   "+description(0)+L"      /      Right   "+description(1));
        const bool individual=target==1 || target==2;
        const unsigned v=individual ? t.effective(target-1) : t.shared;
        SetDlgItemInt(window,622,v,FALSE);
        presetFor(621,v);
        enable(625,individual && t.side[target-1]!=ReleaseDefaults::inherit);
        enable(623,target!=3);
        CheckDlgButton(window,623,BST_UNCHECKED);
    }
    void initTable() {
        table=GetDlgItem(window,603);
        ListView_SetExtendedListViewStyle(table,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_SetBkColor(table,StyleEditor::swapRB(base));
        ListView_SetTextBkColor(table,StyleEditor::swapRB(base));
        ListView_SetTextColor(table,StyleEditor::swapRB(paper));
        RECT rect{};
        GetClientRect(table,&rect);
        constexpr int widths[]{22,26,14,25,13};
        constexpr const wchar_t* titles[]{L"Input",L"Action",L"Mode",L"After release",L"Icon"};
        for(int i=0;i<5;++i) {
            LVCOLUMNW col{};
            col.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;
            col.fmt=LVCFMT_LEFT;
            col.pszText=const_cast<wchar_t*>(titles[i]);
            col.cx=int((rect.right-GetSystemMetrics(SM_CXVSCROLL)-3)*widths[i]/100);
            ListView_InsertColumn(table,i,&col);
        }
        for(int id:{622,631}) SendDlgItemMessageW(window,id,EM_SETLIMITTEXT,5,0);
        SendDlgItemMessageW(window,626,EM_SETLIMITTEXT,64,0);
        SendDlgItemMessageW(window,620,CB_SETCURSEL,0,0);
        SetDlgItemInt(window,631,500,FALSE);
        presetFor(630,500);
        showDefaults();
    }
    unsigned rowId(int row) const {
        LVITEMW item{};
        item.iItem=row;
        item.mask=LVIF_PARAM;
        return ListView_GetItem(table,&item) ? unsigned(item.lParam) : 0;
    }
    std::vector<unsigned> selectedRows() const {
        std::vector<unsigned> ids;
        for(int i=-1;(i=ListView_GetNextItem(table,i,LVNI_SELECTED))>=0;)
            if(auto key=rowId(i)) ids.push_back(key);
        return ids;
    }
    void selectionState(const std::vector<unsigned>& ids) {
        const auto* d=device();
        const bool connected=session && d && d->number==session;
        const bool single=connected && ids.size()<2;
        for(int id:{604,606,607,608,609,610,611,613,IDOK}) enable(id,single);
        enable(605,connected);
        unsigned holds=0;
        if(connected) for(auto id:ids) if(eligible(d->bindings,id)) ++holds;
        for(int id:{630,631,632,633}) enable(id,holds>0);
        display(629,L"AFTER RELEASE     /     "+std::to_wstring(ids.size())+L" selected, "+std::to_wstring(holds)+L" eligible");
        if(ids.size()>1) prompt(L"Bulk editing changes hold delays only. Toggle, timed and hidden actions are skipped.");
        if(single) {
            if(ids.size()==1) select(ids.front());
            else {
                select(input);
                if(!selectedRows().size()) prompt(L"Choose an input or click Press to bind. Use Ctrl or Shift to edit a group.");
            }
        }
    }
    void rebuild(const std::vector<unsigned>& keep={}) {
        populating=true;
        pendingSelection=false;
        SendMessageW(table,WM_SETREDRAW,FALSE,0);
        ListView_DeleteAllItems(table);
        wchar_t query[65]{};
        GetDlgItemTextW(window,626,query,65);
        auto* d=device();
        std::vector<Row> rows;
        constexpr const wchar_t* modes[]{L"Hold",L"Toggle",L"Hidden",L"Pulse"};
        constexpr const wchar_t* icons[]{L"",L"Dot",L"Triangle",L"Diamond",L"Star",L"Arrow"};
        const bool all=checked(627);
        if(d && session && d->number==session) for(unsigned i=1;i<d->bindings.size();++i) {
            const auto& b=d->bindings[i];
            if(i==layerSize || (i>layerSize && !b.modifier)) continue;
            if(!all && !b.label[0] && !b.mode && !b.duration && !d->instant[i]) continue;
            const auto key=(b.modifier ? std::to_wstring(b.modifier)+L" + " : std::wstring())+name(i%layerSize);
            const unsigned ms=d->releaseMs(i);
            const auto time=eligible(d->bindings,i) ?
                (b.duration || d->instant[i] ? L"" : L"Default ")+millis(ms) : std::wstring(L"-");
            Row r{i,eligible(d->bindings,i) ? ms : UINT_MAX,{key,b.label.data(),modes[b.mode],time,icons[b.icon]}};
            if(*query && std::none_of(r.columns.begin(),r.columns.end(),[&](const auto& s) {
                return !s.empty() && FindStringOrdinal(FIND_FROMSTART,s.c_str(),-1,query,-1,TRUE)>=0;
            })) continue;
            rows.push_back(std::move(r));
        }
        std::stable_sort(rows.begin(),rows.end(),[&](const Row& a,const Row& b) {
            int order;
            if(sortColumn==0) order=int(a.id%layerSize)-int(b.id%layerSize);
            else if(sortColumn==3) order=(a.ms>b.ms)-(a.ms<b.ms);
            else order=_wcsicmp(a.columns[sortColumn].c_str(),b.columns[sortColumn].c_str());
            return ascending ? order<0 : order>0;
        });
        int first=-1;
        for(auto& row:rows) {
            LVITEMW item{};
            item.mask=LVIF_TEXT|LVIF_PARAM;
            item.iItem=ListView_GetItemCount(table);
            item.pszText=row.columns[0].data();
            item.lParam=row.id;
            const int pos=ListView_InsertItem(table,&item);
            for(int j=1;j<5;++j) ListView_SetItemText(table,pos,j,row.columns[j].data());
            if(std::find(keep.begin(),keep.end(),row.id)!=keep.end()) {
                ListView_SetItemState(table,pos,LVIS_SELECTED,LVIS_SELECTED);
                if(first<0) first=pos;
            }
        }
        if(first>=0) {
            ListView_SetItemState(table,first,LVIS_FOCUSED,LVIS_FOCUSED);
            ListView_SetSelectionMark(table,first);
            ListView_EnsureVisible(table,first,FALSE);
        }
        for(int col=0;col<5;++col) {
            HDITEMW h{};h.mask=HDI_FORMAT;
            auto header=ListView_GetHeader(table);
            Header_GetItem(header,col,&h);
            h.fmt&=~(HDF_SORTUP|HDF_SORTDOWN);
            if(sortColumn==col) h.fmt|=ascending?HDF_SORTUP:HDF_SORTDOWN;
            Header_SetItem(header,col,&h);
        }
        SendMessageW(table,WM_SETREDRAW,TRUE,0);
        InvalidateRect(table,nullptr,TRUE);
        populating=false;
        selectionState(selectedRows());
        display(628,rows.empty()?L"No results. Clear search or choose Show all inputs.":L"Ctrl or Shift selects multiple rows. Ctrl+A selects all visible rows.");
    }
    void choose(unsigned id) {
        input=id;
        populating=true;
        display(626,L"");
        populating=false;
        rebuild({id});
    }
    void applyDefault(bool inherit) {
        const int target=combo(620);
        if(target<0 || target>3 || (inherit && target!=1 && target!=2)) return;
        unsigned v=ReleaseDefaults::inherit;
        if(!inherit && !readMs(622,v)) return;
        TimingEdit edit(app);
        const bool clear=target!=3 && !inherit && checked(623);
        if(clear && MessageBoxW(window,L"Clear individual hold delays in this scope, including filtered rows?",
                L"Clear custom delays",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return;
        edit.defaults.set(target,v);
        if(clear) edit.clearOverrides(target);
        if(!edit.commit()) { prompt(L"Could not save defaults. Check profile folder permissions."); return; }
        showDefaults();
        rebuild(selectedRows());
        prompt(inherit ? L"This side now follows the global default." :
            clear ? L"Default saved. Custom hold delays cleared in this scope." : L"Default saved. Individual custom delays are unchanged.");
    }
    void applySelected(bool inherit) {
        auto* d=device();
        if(!session || !d || d->number!=session) {refresh();return;}
        auto ids=selectedRows();
        unsigned value=ReleaseDefaults::inherit;
        if(!inherit && !readMs(631,value)) return;
        TimingEdit edit(app);
        auto& change=edit.updates[hand];
        change.stage(*d);
        const auto count=setDurations(change.bindings,change.instant,ids,value);
        if(!count) {prompt(L"Select one or more hold actions.");return;}
        if(!edit.commit()) {prompt(L"Could not save the selected delays.");return;}
        rebuild(ids);
        prompt(std::to_wstring(count)+L" hold delays updated. "+std::to_wstring(ids.size()-count)+L" skipped.");
    }
    INT_PTR tableNotification(NMHDR* header) {
        if(populating) return FALSE;
        if(header->code==LVN_COLUMNCLICK) {
            auto col=reinterpret_cast<NMLISTVIEW*>(header)->iSubItem;
            if(col>=0 && col<5) {
                ascending=col==sortColumn?!ascending:true;sortColumn=col;
                rebuild(selectedRows());
            }
        } else if(header->code==LVN_KEYDOWN) {
            if(reinterpret_cast<NMLVKEYDOWN*>(header)->wVKey=='A' && GetKeyState(VK_CONTROL)<0)
                ListView_SetItemState(table,-1,LVIS_SELECTED,LVIS_SELECTED);
        } else if(header->code==LVN_ITEMCHANGED && !pendingSelection) {
            const auto* change=reinterpret_cast<NMLISTVIEW*>(header);
            if(!(change->uChanged&LVIF_STATE) || !((change->uOldState^change->uNewState)&LVIS_SELECTED)) return FALSE;
            pendingSelection=true;
            PostMessageW(window,WM_APP+4,0,0);
        }
        return FALSE;
    }
