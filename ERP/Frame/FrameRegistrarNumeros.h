#pragma once

#include "ClassInutilizacao.h"
#include "FrameBasico.h"
#include <memory>

// Diz o que aconteceu com uma faixa de numeros, que pode ser digitada, ou com varias ja escolhidas, e pede a
// inutilizacao a Sefaz ou so guarda o motivo, pela ClassInutilizacao.
class FrameRegistrarNumeros : public FrameBasico<wxDialog>
{
public:
    // Sem "faixas", todos os campos comecam vazios. "dispensa" e se o estado da empresa dispensa o pedido a Sefaz.
    FrameRegistrarNumeros(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa,
        const std::vector<ClassInutilizacao::Faixa>& faixas, bool dispensa);

private:
    std::shared_ptr<ClassDatabase> database;
    const wxString empresa;
    const std::vector<ClassInutilizacao::Faixa> faixas;
    wxChoice* m_choModelo = nullptr; // so com uma faixa ou nenhuma, como os tres de baixo
    wxTextCtrl* m_txtSerie = nullptr;
    wxTextCtrl* m_txtPrimeiro = nullptr;
    wxTextCtrl* m_txtUltimo = nullptr;
    wxRadioButton* m_optSemUso;
    wxRadioButton* m_optUsado;
    wxTextCtrl* m_txtMotivo;
    wxStaticText* m_lblTamanho;

    void MostrarTamanho(void);
    ClassInutilizacao::Faixa Digitada(void) const; // lanca ERPException
    wxButton* m_btnRegistrar;
    const bool dispensa;

    bool Pede(void) const { return !dispensa && m_optSemUso->GetValue(); } // a Sefaz
    void MudarBotao(void);
    bool Registrar(void); // false se a pessoa desistiu ou nada foi enviado
};
