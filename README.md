Este proyecto se creo para el test de prueba de la empresa LUMU, el cual consiste en un Monitor de trafico HTTP,
el cual debe dar la cantidad de veces que se accedio a un dominio, y un histograma que agrega un * cada que sobrepase mas de 10 veces una peticion. 

```
Monitoring HTTP traffic on interface 'eno1' for 60 second(s)...

=== HTTP Monitor Summary ===
Total HTTP requests detected: 229
Distinct hosts requested:     9

Top 9 requested hosts:
www.thelegacy.de               65  ******
info.cern.ch                   43  ****
http.badssl.com                35  ***
httpforever.com                25  **
example.net                    21  **
connectivitycheck.gstatic.com  18  *
example.org                    11  *
example.com                    10  *
connectivity-check.ubuntu.com  1  *
```


# Para Construir el proyecto en una terminal Linux

Este proyecto fue compilado para una terminal linux ubuntu 22.04, con el compilador g++ 11.4.0, y para el estandart de C++17. 
el mando para compilarlo es:

```# ./0_compile.sh ```

# Usar el proyecto 
Para correr el proyecto se ejecuta 1_run_monitor.sh que va escanear el  puerto 'eth0' de tu computador por 60 segundos: 

``` # ./1_run_http.monitor.sh ```

Es de aclarar que solo detecta llamadas HTTP, las HTTPS no las detecta, por lo que genere un bash de trafico de dominos con http no seguro, que podemos ejecutar en una segunda terminal:

``` # ./2_run_host.sh ```

# Modo offline
En caso de estar online o querrer usar un archivo pcap, lo puedes probar con 

``` # ./3_run_pcap_file.sh ```

# Complejidad algoritmica 
la complejidad algoritmica es O(nlog(k)) pero dado que k=10, la complejidad esta dada por O(n).

# Se uso Claude code 
Para desarrollar este proyecto se uso la ayuda de claude code, ya que no tengo conocimiento de la libreria
PcapPlusPlus que fue sugerida para desarrollar este proyecto. 
en la carpeta 00-prueba-lumu  se deja constancia del contexto que se uso para que claude tuviera idea de como desarrollar el proyecto.

