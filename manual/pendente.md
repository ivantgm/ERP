# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026 e em 29/12/2026, e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 29/12/2026: o cadastro de produtos (etapas 1 a 4 e 8), o estoque, a tela Sobre e as notas fiscais (etapas 1 a 6 do emissor).

## Mudanças

- Operações > Fiscais, submenu novo: Notas fiscais e Manifesto do destinatário foram para dentro dele. As permissões continuam como estavam.
- Operações > Fiscais > Manifesto do destinatário, tela nova: mostra as notas que outros emitiram para a sua empresa.
  - Buscar na Sefaz traz as notas novas, os cancelamentos e as cartas de correção. Sem mais nada para trazer, a Sefaz só aceita outra busca depois de uma hora, e a tela mostra o horário.
  - Manifestar registra a ciência, a confirmação, a operação não realizada (com o motivo) ou o desconhecimento, em uma ou em várias notas selecionadas.
  - Depois da ciência ou de outra manifestação, o XML completo é baixado e fica gravado. Se faltar algum, use Baixar XML. DANFE e Mais > Salvar XML usam esse arquivo.
  - Ver detalhes mostra a nota e o histórico dela.
- Permissões novas nos grupos de usuários: Manifesto do destinatário, que abre a tela, e Manifestar as notas recebidas. As duas começam desligadas nos grupos que já existem.
- Cadastros > Financeiro, submenu novo, com os cadastros que as contas a pagar e a receber vão usar. As permissões começam desligadas nos grupos que já existem.
  - Bancos, Carteiras de cobrança, Centros de custo, Feriados, Formas de pagamento e Plano de contas já vêm preenchidos, e podem ser alterados.
  - Contas correntes: contas em bancos e caixas, com as empresas que podem usar cada uma. Já vem com o Caixa geral.
  - Plano de contas: o programa monta o código de cada conta. Em uma conta nova, o número já vem com o próximo quando a pessoa escolhe a conta acima. Com o número vazio, usa o próximo. O botão Árvore mostra as contas em árvore, para escolher uma.
- Operações > Contas a Pagar e Operações > Contas a Receber, submenus novos, com os cadastros Contas a pagar e Contas a receber. As permissões começam desligadas nos grupos que já existem.
  - Com mais de uma parcela, o programa mostra os vencimentos e os valores para conferir antes de gravar. Cada parcela vira uma conta. Ao excluir uma, dá para excluir todas as que estão em aberto.
  - A aba Rateio divide a conta entre planos de contas e centros de custo, em percentual. A aba Ocorrências guarda anotações.
  - A previsão é o vencimento ou, se ele cair em fim de semana ou feriado, o próximo dia útil.
  - A pesquisa abre nas contas em aberto, e filtra também as vencidas, as pagas, e um período do vencimento, do pagamento ou da emissão.
- Operações > Contas a Pagar > Pagar contas e Operações > Contas a Receber > Receber contas, telas novas, para uma ou várias contas de uma vez. Os botões Pagar e Receber também estão nos cadastros das contas. As permissões, e a de estornar, começam desligadas nos grupos que já existem.
  - Dá para baixar só uma parte, e o resto continua em aberto. Juros, desconto e tarifa são digitados em cada conta. O pagamento pode ter mais de uma forma, cada uma com a sua conta corrente e o dia em que o dinheiro entra ou sai.
  - O botão Baixas mostra os pagamentos de uma conta e permite estornar. O valor volta a ficar em aberto.
  - Plano de contas: o campo Usar na baixa para diz em que conta entram os juros, os descontos e as tarifas. Já vem preenchido.
- Operações > Financeiro, submenu novo, com Lançamentos avulsos, Transferências entre contas e Extrato de contas, telas novas. As permissões começam desligadas nos grupos que já existem.
  - Lançamento avulso: dinheiro que entrou ou saiu sem ser de uma conta a pagar ou a receber, com rateio.
  - Transferência: aparece como saída em uma conta e entrada na outra. A tarifa do banco é um lançamento avulso.
  - Extrato: abre no mês atual, com o saldo anterior, as entradas, as saídas e o saldo depois de cada lançamento. O botão Abrir mostra o cadastro do lançamento.
  - Contas correntes: os campos Saldo inicial e Dia do saldo inicial. A conta não aceita lançamentos antes desse dia.
- Operações > Financeiro > Conciliação bancária e Cadastros > Financeiro > Regras do extrato, telas novas. As permissões, e a de reabrir o período fechado, começam desligadas nos grupos que já existem.
  - Importar OFX lê o arquivo do banco. O mesmo arquivo pode ser importado de novo, sem repetir as linhas.
  - A tela sugere o lançamento de cada linha, pelo valor e pela data. Da linha também dá para baixar uma conta, lançar um avulso ou uma transferência, que já ficam conciliados.
  - Regras do extrato: um pedaço do histórico, como TARIFA, diz o plano de contas do lançamento, ou que a linha deve ser ignorada.
  - Sem o arquivo, Conciliar sem o extrato marca o que apareceu no banco. Desfazer volta atrás.
  - Fechar até esta data confere o saldo do banco e trava os lançamentos até esse dia.
- Operações > Financeiro > Fluxo de caixa previsto, Posição por pessoa e Resultado por plano de contas, telas novas. As permissões começam desligadas nos grupos que já existem. Em todas, Ver lançamentos mostra o que forma cada linha.
  - Fluxo de caixa previsto: o saldo de hoje e o que há para receber e pagar, por dia, semana ou mês, com aviso do dia em que o saldo fica negativo.
  - Posição por pessoa: o que está em aberto, vencido e a vencer, e o que foi recebido e pago no período.
  - Resultado por plano de contas: receitas, custos e despesas, pela data da baixa ou da emissão, com o rateio.
  - Plano de contas: o campo Entra no resultado. Já vem preenchido.
- Pagar contas e Receber contas: o botão Remanejar troca as contas escolhidas por outras, com novos vencimentos, acréscimo ou desconto. Ver remanejamento mostra as antigas e as novas, e permite desfazer enquanto nenhuma nova foi paga. A permissão de remanejar começa desligada nos grupos que já existem.
- Pesquisas: a pesquisa com o campo vazio também fica memorizada. Na próxima vez, a tela abre com o campo vazio.
- Usuários e grupos de usuários: o botão direito na árvore de permissões tem as opções Desabilitar Tudo e Inverter. No usuário, só mudam os itens modificáveis.

## Imagens

- As de `produto`, `gerar-grade`, `movimento-estoque`, `saldo-estoque`, `empresa`, `empresa-cadastro`, `nota`, `nota-item`, `nota-email`, `danfe` e `danfe-nfce` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
