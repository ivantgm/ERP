#pragma once

#include "ClassSchemaNFe.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <wx/wx.h>
#include <wx/notebook.h>
#include <map>

// Ferramentas > Experimentais > Conversor de Schemas NF-e: abre o pacote de schemas (XSD), mostra o
// catalogo de campos que sai dele, compara com um anterior, grava em JSON e completa um layout com ele.
class FrameConversorNFe : public FrameBasico<wxFrame>
{
public:
    explicit FrameConversorNFe(wxWindow* parent);

protected:
    wxButton* BotaoEsc(void) const override { return m_btnFechar; }

private:
    ClassSchemaNFe::Json catalogo; // null = nada aberto
    DataSet campos, situacoes, diferencas; // sem o filtro
    wxTextCtrl* m_txtProcurar;
    wxNotebook* m_abas;
    Grid* m_gridCampos;
    Grid* m_gridSituacoes;
    Grid* m_gridDiferencas;
    wxStaticText* m_lblResumo;
    wxButton* m_btnComparar;
    wxButton* m_btnSalvar;
    wxButton* m_btnLayout;
    wxButton* m_btnFechar;

    wxString Escolher(const wxString& titulo); // vazio se cancelar
    void Abrir(void);
    void Comparar(void);
    void Salvar(void);
    void CompletarLayout(void);
    void Filtrar(void);

    using NomesCST = std::map<wxString, std::map<wxString, wxString>>; // por campo da familia tributaria e codigo
    static NomesCST LerNomes(void);
    size_t MontarSituacoes(const NomesCST& nomes); // devolve quantos CST estao sem nome no ERP
};
