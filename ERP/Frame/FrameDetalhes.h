#pragma once

#include "FrameBasico.h"
#include "PanelJson.h"

// Um registro de uma consulta que nao e um cadastro, como a do manifesto, so para ver.
class FrameDetalhes : public FrameBasico<wxDialog>
{
public:
    // "registro" e o caminho no ClassRegistro para o ajuste das tabelas.
    FrameDetalhes(wxWindow* parent, const wxString& titulo, const PanelJson::Json& dados, const PanelJson::Json& estrutura, const wxString& registro);
};
