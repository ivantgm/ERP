#pragma once

#include "FrameBasico.h"
#include <wx/notebook.h>
#include <memory>
#include <string>
#include <vector>

class Grid;

// O que o ERP conversou com a Sefaz (tabela webservice_log), da mais recente para a mais antiga: cada chamada, com
// o request e o response inteiros. So mostra.
class FrameComunicacao : public FrameBasico<wxDialog>
{
public:
    // De uma nota ou, se "nota" for vazia, as ultimas da empresa. Lanca ERPException.
    FrameComunicacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa, const wxString& nota);

private:
    std::shared_ptr<ClassDatabase> database;
    std::vector<wxString> ids; // na ordem da tabela
    int linha = -1; // que esta sendo mostrada
    std::string xml[2]; // enviado e recebido, como estao no banco
    Grid* m_grid;
    wxNotebook* m_abas;
    wxTextCtrl* m_txt[2];

    void Mostrar(int linha);
    void Salvar(void);
};
