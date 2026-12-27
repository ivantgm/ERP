#include "ImageCtrl.h"
#include "ClassImagem.h"
#include "Util.h"

ImageCtrl::ImageCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : FileCtrl(parent, campo, valor)
{
    m_miniatura = new Miniatura(this, FromDIP(wxSize(300, 300)));
    m_miniatura->SetConteudo(TextoDoJson(valor));

    wxSizer* botoes = GetSizer();
    SetSizer(nullptr, false); // sem apagar: ele vai para dentro do outro
    wxBoxSizer* coluna = new wxBoxSizer(wxVERTICAL);
    coluna->Add(m_miniatura, 1, wxEXPAND);
    coluna->Add(botoes, 0, wxEXPAND | wxTOP, 4);
    SetSizer(coluna);
}

wxString ImageCtrl::Carregar(const wxString& arquivo) const
{
    const wxBusyCursor espera;
    return ClassImagem::LerArquivo(arquivo);
}

void ImageCtrl::AoMudar(void)
{
    m_miniatura->SetConteudo(TextoDoJson(Conteudo()));
}
