#include "FileCtrl.h"
#include "ArquivoBanco.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/filedlg.h>

using Json = JSONCtrl::Json;

static const int MAXIMO_ARQUIVO = 1024 * 1024; // bytes, sem tamanho_maximo

FileCtrl::FileCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxPanel(parent), JSONCtrl(campo, valor), conteudo(valor)
{
    m_txtArquivo = new TextCtrl(this, wxTE_READONLY);
    m_txtArquivo->ChangeValue(TextoDoArquivo(valor, "Arquivo gravado"));
    // As letras nao podem ser as das tabelas nem as do cadastro, que ficam na mesma tela.
    m_btnEscolher = new wxButton(this, wxID_ANY, "Escol&her");
    m_btnRemover = new wxButton(this, wxID_ANY, "Re&mover");
    m_btnEscolher->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Escolher(); });
    m_btnRemover->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetConteudo("", wxEmptyString); });

    wxBoxSizer* linha = new wxBoxSizer(wxHORIZONTAL);
    linha->Add(m_txtArquivo, 1, wxALIGN_CENTER_VERTICAL);
    linha->Add(m_btnEscolher, 0, wxLEFT, 4);
    linha->Add(m_btnRemover, 0, wxLEFT, 4);
    SetSizer(linha);
}

// O conteudo nao aparece: so o tamanho.
wxString FileCtrl::TextoDoArquivo(const Json& valor, const wxString& nome)
{
    const wxString texto = TextoDoJson(valor);
    const size_t bytes = ArquivoBanco::Eh(texto) ? static_cast<size_t>(ArquivoBanco::Ler(texto).bytes) : texto.length() / 2;
    return bytes == 0 ? wxString() : nome + (bytes < 1024 ? wxString::Format(" (%d bytes)", static_cast<int>(bytes)) :
        wxString::Format(" (%d KB)", static_cast<int>((bytes + 1023) / 1024)));
}

void FileCtrl::PermitirEdicao(bool permitir)
{
    m_btnEscolher->Enable(permitir);
    m_btnRemover->Enable(permitir);
}

void FileCtrl::Limpar(void)
{
    conteudo = "";
    m_txtArquivo->Limpar();
    AoMudar();
}

void FileCtrl::SetConteudo(const Json& novo, const wxString& texto)
{
    conteudo = novo;
    m_txtArquivo->ChangeValue(texto);
    AoMudar();
    Alterou();
}

wxString FileCtrl::Carregar(const wxString& arquivo) const
{
    const int maximo = TamanhoDoAtributo(No(), "tamanho_maximo");
    return LerArquivoHex(arquivo, maximo > 0 ? maximo : MAXIMO_ARQUIVO);
}

wxString FileCtrl::Filtro(const Json& no, const wxString& nome)
{
    wxString filtro;
    for (const Json& extensao : Atributo(no, "extensoes")) {
        filtro += (filtro.empty() ? "*." : ";*.") + wxString::FromUTF8(extensao.get<std::string>());
    }
    return filtro.empty() ? wxString("Todos os arquivos|*") : nome + " (" + filtro + ")|" + filtro;
}

void FileCtrl::Escolher(void)
{
    wxFileDialog dialogo(wxGetTopLevelParent(this), "Escolher arquivo", wxEmptyString, wxEmptyString, Filtro(No(), Nome()),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    try {
        const Json valor = Carregar(dialogo.GetPath()).utf8_string();
        SetConteudo(valor, TextoDoArquivo(valor, dialogo.GetFilename()));
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
