#pragma once

#include "JSONCtrl.h"
#include <wx/datetime.h>

// Campo de data. Aceita a data com ou sem os sinais, e a mostra com eles ao sair, no
// formato curto do sistema operacional, sempre com dois digitos no dia e no mes e quatro
// no ano. O que faltar vem da data de hoje: com dd/mm/aaaa, "01" e o dia 1 deste mes, e
// "0102", 1 de fevereiro deste ano. Ano com dois digitos passa a ter quatro.
//
// A preenche com a data de hoje (agora), e C abre o calendario.
//
// Uma data invalida fica no campo como foi digitada: quem usa o controle avisa, com Data().
//
// Nos dados, a data e "2026-12-24", com ou sem hora depois, ou "24/12/2026". O que mudar sai
// no formato em que estava, com a mesma hora.
class DateTextCtrl : public wxTextCtrl, public JSONCtrl
{
public:
    DateTextCtrl(wxWindow* parent, const Campo& campo, const Json& valor);
    explicit DateTextCtrl(wxWindow* parent); // sem ser um campo do PanelJson

    wxWindow* Janela(void) override { return this; }
    int Largura(void) const override { return LARGURA_FIXA; }
    bool Estica(void) const override { return false; }
    wxString Texto(void) const override; // em ISO, igual com ou sem os sinais
    void Preencher(const Json& valor) override;
    void Focar(void) override;
    void Limpar(void) override { ChangeValue(wxEmptyString); }
    void Conferir(void) const override;
    bool ConfereAoSair(void) const override { return true; }
    void PermitirEdicao(bool permitir) override { SetEditable(permitir); }

    // A data de um valor dos dados. wxInvalidDateTime se nao for uma.
    static wxDateTime DataDoJson(const wxString& texto);
    static wxString TextoDaCelula(const Json& valor); // com a hora, se tiver

    // wxInvalidDateTime se estiver vazio. Lanca ERPException se a data for invalida.
    wxDateTime Data(void) const { return TextoParaData(GetValue()); }
    void SetData(const wxDateTime& data) { ChangeValue(DataParaTexto(data)); }

    void Formatar(void) override; // poe os sinais, se a data for valida
    void AbrirCalendario(void);

    // Conversoes no formato do sistema. A primeira lanca ERPException se a data for
    // invalida; texto vazio e wxInvalidDateTime, e o contrario tambem.
    static wxDateTime TextoParaData(const wxString& texto);
    static wxString DataParaTexto(const wxDateTime& data);
    // Data inteira ou uma parte dela, como "24/12", na ordem do banco: "12-24".
    static wxString TextoParaBusca(const wxString& texto);
    static wxString Modelo(void); // como "dd/mm/aaaa"

protected:
    Json Ler(void) const override;

private:
    void Criar(void);
    void Digitar(const wxDateTime& data); // como se a pessoa tivesse digitado
    void OnTecla(wxKeyEvent& event);
};
