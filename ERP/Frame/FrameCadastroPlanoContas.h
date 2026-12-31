#pragma once

#include "FrameCadastro.h"

// Plano de contas, em arvore. O codigo de cada conta comeca com o da conta acima, e muda tambem nas
// de baixo quando o dela muda.
class FrameCadastroPlanoContas : public FrameCadastro
{
public:
    FrameCadastroPlanoContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AntesDeRestaurar(const Json& registro) override;

private:
    wxString pai_da_tela; // conta acima do registro novo

    void SugerirNumero(void); // o proximo da conta acima, quando a pessoa escolhe uma
    void MostrarArvore(void); // como o Localizar, com as contas em arvore
    void ConferirUso(const Json& registro); // so uma conta tem cada uso na baixa
    // O codigo e o "entra no resultado" das que ficam abaixo desta, em todos os niveis, tambem das excluidas, que podem voltar.
    void AcertarAbaixo(const wxString& id, const wxString& codigo, bool resultado);
    bool EntraNoResultado(const wxString& id); // o da conta
    // Codigo da conta, ou vazio se ela nao existir ou estiver excluida.
    wxString CodigoDe(const wxString& id);
    // O numero com os zeros das outras contas que ficam em "pai" ou, vazio, o proximo delas.
    wxString Numerar(const wxString& numero, const wxString& pai, const wxString& id);
};
