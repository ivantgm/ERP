#pragma once

#include "ClassDatabase.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <wx/wx.h>
#include <wx/splitter.h>
#include <wx/stc/stc.h>
#include <wx/treectrl.h>
#include <memory>

class FrameTerminalSQL : public FrameBasico<wxFrame>
{
public:
    FrameTerminalSQL(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

    // Troca a conexao sem perder o texto digitado.
    void SetDatabase(std::shared_ptr<ClassDatabase> database);

private:
    std::shared_ptr<ClassDatabase> database;
    std::vector<TabelaInfo> estrutura;
    wxSplitterWindow* m_splitPrincipal;
    wxSplitterWindow* m_splitSuperior;
    wxTreeCtrl* m_tree;
    wxStyledTextCtrl* m_texto;
    Grid* m_grid;

    void ConfigurarEditor(void);
    void CarregarEstrutura(void);

    void OnExecutarSQL(wxCommandEvent& event);
};
