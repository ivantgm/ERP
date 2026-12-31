#pragma once

#include "FrameCadastroMovimento.h"

// Base das contas a pagar e a receber, que sao os tipos P e R da tabela movimento_financeiro. O
// valor da conta a pagar e negativo no banco e positivo na tela.
//
// Uma conta nova com mais de uma parcela passa pela FrameParcelas, e cada parcela vira um registro.
// Depois de paga ou recebida, a conta nao muda mais.
class FrameCadastroTitulo : public FrameCadastroMovimento
{
protected:
    FrameCadastroTitulo(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database);

    void AoLer(Json& registro) override;
    void AntesDeEditar(const Json& registro) override;
    void AoMudarModo(void) override;
    void AntesDeGravar(Json& registro) override;
    void AoGravar(const Json& registro) override;
    void AntesDeExcluir(const Json& registro) override;
    wxString PerguntaExcluir(const Json& registro) const override;
    void AoExcluir(const Json& registro) override;

private:
    const std::string tipo;
    std::vector<ClassFinanceiro::Parcela> parcelas; // da conta que esta sendo gravada, se for mais de uma
    wxButton* m_btnBaixar;
    int excluir_outras = 0; // parcelas em aberto que saem junto

    bool Pagar(void) const { return tipo == "P"; }
    void TrocarSinal(Json& registro) const; // entre o banco e a tela, na conta a pagar
    void Parcelar(Json& registro);
    void Baixar(void);
    void MostrarBaixas(void);
    void MostrarRemanejamento(void);
};
