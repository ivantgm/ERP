#include "ClassConfig.h"
#include "ClassException.h"
#include "FrameConfigBanco.h"
#include "FrameLogin.h"
#include "FramePrincipal.h"
#include <wx/wx.h>

class AppERP : public wxApp
{
public:
    bool OnInit() override;
    bool OnExceptionInMainLoop() override;
};

wxIMPLEMENT_APP(AppERP);

bool AppERP::OnInit()
{
    if (!wxApp::OnInit()) {
        return false;
    }
    wxSetlocale(LC_CTYPE, ""); // sem isso, Upper() e Lower() ignoram as letras com acento

    std::shared_ptr<ClassConfig> config;
    bool sem_conexoes = false;
    try {
        config = std::make_shared<ClassConfig>();
        sem_conexoes = config->Listar().empty();
    }
    catch (const ERPException& e) {
        wxMessageBox(wxString::Format(L"Não foi possível abrir a configuração \"%s\".\n\n%s",
            ClassConfig::Arquivo(), e.Mensagem()), "Erro", wxOK | wxICON_ERROR);
        return false;
    }

    // Todas foram excluidas: cadastra uma antes do login. Na primeira execucao, a
    // ClassConfig ja cria a conexao com o banco local.
    if (sem_conexoes) {
        FrameConfigBanco dialogo(nullptr, *config);
        dialogo.ShowModal();
    }

    FrameLogin login(nullptr, *config);
    if (!login.EntrarSozinho() && login.ShowModal() != wxID_OK) {
        return false;
    }

    FramePrincipal* frame = new FramePrincipal(config, login.GetSessao());
    frame->Show(true);
    return true;
}

// Rede de seguranca: excecao que nenhuma tela tratou vira mensagem, em vez de
// fechar o programa.
bool AppERP::OnExceptionInMainLoop()
{
    wxString mensagem = "Erro inesperado.";
    try {
        throw;
    }
    catch (const ERPException& e) {
        mensagem = e.Mensagem();
    }
    catch (const std::exception& e) {
        mensagem = wxString::FromUTF8(e.what());
    }
    catch (...) {
    }
    wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR);
    return true;
}
