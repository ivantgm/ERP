#pragma once

#include "ClassCertificado.h"
#include "ClassDatabase.h"
#include <functional>
#include <memory>
#include <string>

// Conversa com os webservices da Sefaz: SOAP 1.2 por HTTPS, com o certificado da empresa. A NF-e e a NFC-e tem
// enderecos diferentes, e o Ambiente Nacional, que atende quem recebe as notas, tem outros. Por enquanto, so em homologacao.
//
// Cada chamada fica na tabela webservice_log. O request e gravado antes do envio e o response depois, sempre fora
// de uma transacao: se a conexao ou o programa cair no meio, o que foi enviado continua la. Nao chame dentro de
// uma Transacao.
//
// A empresa pode apontar para o MockNFe, o simulador, com o endereco e o certificado dele na aba Emissao de notas. So vale
// em homologacao.
//
// Com a Sefaz do estado fora do ar, ela mesma liga a SVC, a Sefaz Virtual de Contingencia, que autoriza a NF-e no lugar dela
// (ver Contingencia()). A NFC-e nao tem isso.
class ClassSefaz
{
public:
    // Quem espera a resposta: recebe a parte demorada, que nao usa o banco nem a tela e pode rodar em outra
    // thread, e so volta quando ela terminar. Sem ele, a tela fica parada.
    using Executor = std::function<void(const std::function<void(void)>&)>;

    // No lugar do modelo, para a distribuicao de DF-e e a manifestacao do destinatario (ver ClassManifesto).
    static constexpr const char* NACIONAL = "AN";

    // Le os dados da empresa e abre o certificado. Lanca ERPException se faltar algo para usar a Sefaz.
    ClassSefaz(ClassDatabase& database, const wxString& empresa, const wxString& modelo, const Executor& executor = nullptr); // 55, 65 ou NACIONAL

    int Ambiente(void) const { return 2; } // homologacao
    const wxString& UF(void) const { return uf; }
    bool Simulador(void) const { return !simulador.empty(); }
    const wxString& EnderecoSimulador(void) const { return simulador; } // vazio na Sefaz
    int CodigoUF(void) const; // do IBGE
    // A do endereco da empresa. Lanca ERPException se ela estiver sem o municipio.
    static wxString LerUF(ClassDatabase& database, const wxString& empresa);
    const ClassCertificado& Certificado(void) const { return *certificado; }

    // A SVC que atende o estado, com o tpEmis dela: 6, a SVC-AN, ou 7, a SVC-RS.
    static int FormaSVC(const wxString& uf);
    static wxString NomeSVC(int forma) { return forma == 6 ? "SVC-AN" : "SVC-RS"; }
    // Ligada, o status, a autorizacao e a consulta vao para a SVC. Os eventos e a inutilizacao, sempre para o estado.
    void Contingencia(bool ligada);

    struct Resposta
    {
        int cstat = 0; // da nota ou do evento ou, se nem foram processados, do pedido; 0 se nao deu para entender
        wxString xmotivo;
        std::string xml;    // dentro do SOAP, como veio
        wxString erro;      // o que falhou; vazio se respondeu
        long http = 0;      // o codigo HTTP; 0 se nao respondeu
        bool enviou = true; // false se nem conectou: com certeza, nada foi processado
        wxString Texto(void) const; // para mostrar
    };
    // Uma falha da conexao nao lanca nada: vem em "erro".
    Resposta Status(void);
    Resposta Autorizar(const std::string& nfe, const wxString& nota); // "nfe" e o elemento NFe assinado
    Resposta Consultar(const wxString& chave, const wxString& nota);
    Resposta Evento(const std::string& evento, const wxString& lote, const wxString& nota); // o elemento evento assinado
    Resposta Inutilizar(const std::string& pedido); // o elemento inutNFe assinado (ver ClassInutilizacao)
    // So no Ambiente Nacional. "documento" e o CNPJ ou o CPF da empresa, e "pedido", o distNSU, o consNSU ou o consChNFe.
    Resposta Distribuir(const wxString& documento, const std::string& pedido);
    static std::string Lote(const std::string& evento, const std::string& id); // como ele vai: o elemento envEvento

    // O texto da primeira tag com este nome, ou o elemento inteiro, como esta no XML. Vazio se nao houver.
    static wxString Tag(const std::string& xml, const std::string& nome);
    static std::string Elemento(const std::string& xml, const std::string& nome);

private:
    ClassDatabase& database;
    Executor executor;
    wxString empresa;
    bool nfce, nacional, contingencia = false;
    wxString uf;
    wxString simulador;             // endereco; vazio = a Sefaz do estado
    std::string confiar;            // certificado do simulador
    std::unique_ptr<ClassCertificado> certificado;

    struct Conexao;
    enum class Servico { Status, Autorizacao, Consulta, Evento, Inutilizacao, Distribuicao };
    wxString Endereco(Servico servico) const;
    Resposta Chamar(Servico servico, const std::string& xml, const wxString& nota);
    static void Conectar(Conexao& conexao);
};
