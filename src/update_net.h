#pragma once
#include "update_core.h"
namespace trmod {
namespace update {
void begin();              // update_ui.cpp: from DllMain, before a file of TRR is read
void wait_for_last();      // before all else: the game that has just updated itself and started this one is gone
void open_in_browser(const wchar_t* what);
void open_page();          // the page with the edition that updates itself, in the browser
void at_start();           // from the run export
bool online();             // this DLL may ask GitHub
bool send_report(const std::string& form, const std::string& boundary, std::string& number, std::string& why);
bool fetch_list(std::string& text, std::string& why);
bool fetch_pack(const Pack& k, uint64_t at, uint64_t n, const std::wstring& to, Progress& p, std::string& why);
}  // namespace update
}  // namespace trmod
