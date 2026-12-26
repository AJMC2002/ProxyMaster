//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/images_export_window.hpp>
#include <gui/control/select_card_list.hpp>
#include <data/settings.hpp>
#include <data/set.hpp>
#include <data/format/formats.hpp>
#include <script/parser.hpp>
#include <script/context.hpp>
#include <util/tagged_string.hpp>
#include <util/file_utils.hpp>
#include <wx/dirdlg.h>
#include <wx/filename.h>

// ----------------------------------------------------------------------------- : ImagesExportWindow

ImagesExportWindow::ImagesExportWindow(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices)
  : ExportWindowBase(parent, _TITLE_("select cards export"), set, choices)
{
  // init controls
  GameSettings& gs = settings.gameSettingsFor(*set->game);
  format    = new wxTextCtrl(this, wxID_ANY, gs.images_export_filename);
  example   = new wxStaticText(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
  conflicts = new wxChoice  (this, wxID_ANY);
  conflicts->Append(_BUTTON_("keep old"));         // 0
  conflicts->Append(_BUTTON_("overwrite"));        // 1
  conflicts->Append(_BUTTON_("number"));           // 2
  conflicts->Append(_BUTTON_("number overwrite")); // 3
  conflicts->SetSelection(gs.images_export_conflicts);
  // this is the same setting as in the preferences window
  scale     = new wxChoice  (this, wxID_ANY);
  scale->Append(_LABEL_("export around 300"));
  scale->Append(_LABEL_("export force 300"));
  scale->Append(_LABEL_("export force 150"));
  for (int i : Settings::scale_choices) {
    scale->Append(String::Format(_("%d%%"), i));
  }
  int selected_scale = settings.default_stylesheet_settings.export_scale_selection();
  scale->SetSelection(selected_scale >= 0 && selected_scale < (int)scale->GetCount() ? selected_scale : 0);
  // init sizers
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
    wxSizer* s2 = new wxStaticBoxSizer(wxVERTICAL, this, _LABEL_("export filenames"));
      s2->Add(new wxStaticText(this, -1, _LABEL_("filename format")),    0, wxALL, 4);
      s2->Add(format,                                                    0, wxEXPAND | (wxALL & ~wxTOP), 4);
      s2->Add(example,                                                   0, wxEXPAND | (wxALL & ~wxTOP), 4);
      s2->Add(new wxStaticText(this, -1, _HELP_("filename format")),     0, wxALL & ~wxTOP, 4);
      s2->Add(new wxStaticText(this, -1, _LABEL_("filename conflicts")), 0, wxALL, 4);
      s2->Add(conflicts,                                                 0, wxEXPAND | (wxALL & ~wxTOP), 4);
      s2->Add(new wxStaticText(this, -1, _LABEL_("export resolution")),  0, wxALL, 4);
      s2->Add(scale,                                                     0, wxEXPAND | (wxALL & ~wxTOP), 4);
    s->Add(s2, 0, wxEXPAND | wxALL, 8);
    wxSizer* s3 = ExportWindowBase::Create();
    s->Add(s3, 1, wxEXPAND | (wxALL & ~wxTOP), 8);
    s->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | (wxALL & ~wxTOP), 8);
  if (wxWindow* btn = FindWindow(wxID_OK)) btn->SetLabel(_BUTTON_("export images"));
  SetSizer(s);
  s->SetSizeHints(this);
  SetSize(500,-1);
  format->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { updateExample(); });
  updateExample();
}

void ImagesExportWindow::update() {
  ExportWindowBase::update();
  updateExample();
}

void ImagesExportWindow::updateExample() {
  String name;
  if (!cards->empty()) {
    try {
      ScriptP script = parse(format->GetValue(), nullptr, true);
      name = clean_export_filename(untag(set->getContext(cards->front()).eval(*script)->toString()));
    } catch (const Error&) {
      // not a valid script (yet), the user is still typing
    }
  }
  example->SetLabelText(name.empty() ? String() : _LABEL_1_("filename example", name));
}

// ----------------------------------------------------------------------------- : Exporting the images

void ImagesExportWindow::onOk(wxCommandEvent&) {
  // Update settings
  GameSettings& gs = settings.gameSettingsFor(*set->game);
  gs.images_export_filename  = format->GetValue();
  int sel = conflicts->GetSelection();
  if      (sel == 0) gs.images_export_conflicts = CONFLICT_KEEP_OLD;
  else if (sel == 1) gs.images_export_conflicts = CONFLICT_OVERWRITE;
  else if (sel == 2) gs.images_export_conflicts = CONFLICT_NUMBER;
  else               gs.images_export_conflicts = CONFLICT_NUMBER_OVERWRITE;
  settings.default_stylesheet_settings.export_scale_selection = scale->GetSelection();
  // Select folder
  wxDirDialog dialog(this, _TITLE_("export images"), settings.default_export_dir);
  if (dialog.ShowModal() != wxID_OK) return;
  settings.default_export_dir = dialog.GetPath();
  // Export
  wxFileName path(settings.default_export_dir, _("x")); // the name is replaced for each card
  export_image(set, getSelection(), path.GetFullPath(), gs.images_export_filename, gs.images_export_conflicts);
  // Done
  EndModal(wxID_OK);
}


BEGIN_EVENT_TABLE(ImagesExportWindow,ExportWindowBase)
  EVT_BUTTON       (wxID_OK,  ImagesExportWindow::onOk)
END_EVENT_TABLE  ()
