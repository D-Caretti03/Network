# Socket in C
---
```bash
git clone https://github.com/D-Caretti03/Network.git
```
### Ping 
Manda ECHO_REQUEST ICMP all'host specificato e calcola il rtt
```bash
make
sudo ./myping <host>
```
---
### Scan
Trova i dispositivi all'interno della propria rete indicandone e il nome.
Prova anche ad aprire una connessione TCP con gli host e indica se ha una porta aperta.
```bash
make
./scan
```
---
### Traceroute
Stampa il percorso che i pacchetti eseguono prima di arrivare all'host specificato.
Sfrutta il TTL del protocollo IP e riceve una risposta ICMP_TIME_EXCEEDED da ogni host sul percorso.
```bash
make
sudo ./mytraceroute <host>
``` 