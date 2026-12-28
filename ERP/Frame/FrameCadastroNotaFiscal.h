#pragma once

#include "ClassEventoNFe.h"
#include "ClassNotaFiscal.h"
#include "FrameCadastro.h"

// Notas fiscais, a NF-e e a NFC-e (ver ClassNotaFiscal), a emissao da NF-e (ver ClassEmissorNFe) e o que se faz com ela
// depois: o DANFE, o e-mail (ver ClassDocumentoNFe), o cancelamento e a carta de correcao (ver ClassEventoNFe).
//
// Os impostos sao calculados enquanto a pessoa digita, no item e na nota. O que ela muda a mao, se tiver a
// permissao, fica com o nome em outra cor, e nao e mais calculado ate ela apagar o campo.
class FrameCadastroNotaFiscal : public FrameCadastro
{
public:
    FrameCadastroNotaFiscal(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AoIniciar(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    void AoExcluir(const Json& registro) override;
    void Gravar(void) override;

private:
    ClassNotaFiscal nota;
    bool muda_impostos = false; // a permissao
    wxButton* m_btnEmitir;
    wxButton* m_btnDanfe;
    wxButton* m_btnEmail;
    wxButton* m_btnMais;

    void AtualizarBotoes(void);
    void Emitir(void);
    void MostrarMais(void); // o menu com o que se usa menos
    void SalvarXML(void);
    void MostrarDanfe(void);
    void MostrarEvento(ClassEventoNFe::Tipo tipo);
    void EnviarEvento(ClassEventoNFe::Tipo tipo);
    void EnviarEmail(void);
    static ClassSefaz::Executor Esperar(wxWindow* janela, const wxString& texto); // roda a tarefa com a janela de espera

    wxString LerId(PanelJson& formulario, const char* lookup); // vazio se nao houver
    // Poe nos campos o que veio de outro cadastro. "no" sao os atributos do objeto do formulario.
    void Preencher(PanelJson& formulario, const Json& no, const ClassNotaFiscal::Valores& valores);
    void PreencherLocal(PanelJson& formulario, const std::string& local);
    void Recalcular(PanelJson& formulario, const Json::json_pointer& campo);
    void MostrarAvisos(wxWindow* janela); // do ultimo calculo
    void PrepararItem(const Json::json_pointer& lista, Json& item);
    void AbrirItem(const Json::json_pointer& lista, PanelJson& formulario);
    void AoMudarItem(PanelJson& formulario, const Json::json_pointer& campo);
    void AoSairDoImposto(PanelJson& formulario, const Json::json_pointer& campo);
    // Os nomes dos campos que a pessoa mudou, no item e com a outra cor na tela.
    void PorNomesAlterados(Json& item);
    static void DestacarAlterados(PanelJson& formulario, const Json& item);
    void Tentar(PanelJson& formulario, const std::function<void(void)>& acao);
};
