# WinxClubSM

# Dispozitiv de udare a plantelor  
Proiect Sisteme cu Microprocesoare

## Descriere generală
Proiectul constă în realizarea unui sistem automat de irigație bazat pe o placă Raspberry Pi Pico 2W, care monitorizează umiditatea solului și udă plantele în mod automat. Sistemul afișează informații relevante pe un display și adaptează frecvența udării în funcție de tipul plantei detectate.

## Scopul sistemului
- Monitorizarea nivelului de umiditate al solului  
- Udarea automată a plantelor atunci când este necesar  
- Afișarea datelor pe un display  
- Adaptarea udării în funcție de tipul plantei (ex: cactus, aloe)  

## Componente hardware
- Raspberry Pi Pico 2W – unitatea centrală de control  
- Senzor de umiditate a solului  
- Display (LCD/OLED)  
- Mini pompă de apă  
- Mini bazin (rezervor) de apă  
- Modul releu sau tranzistor pentru controlul pompei  
- Sistem de identificare a plantei (RFID / cameră / selecție manuală)  
- Tuburi pentru transportul apei  
- Sursă de alimentare  

## Cerințe funcționale

### Monitorizare
- Măsurarea periodică a umidității solului  
- Procesarea datelor de la senzor  

### Decizie de irigare
- Compararea umidității cu un prag prestabilit  
- Determinarea necesității udării  

### Control irigare
- Activarea pompei pentru udare  
- Oprirea pompei la atingerea nivelului optim sau după un timp prestabilit  

### Afișare date
- Nivelul umidității (%)  
- Starea sistemului (udare / standby)  
- Tipul plantei detectate  

### Identificare plantă
- Detectarea tipului de plantă (ex: cactus, aloe)  
- Selectarea automată a parametrilor de udare:
  - prag de umiditate  
  - frecvență udare  

### Management apă
- Utilizarea unui rezervor de apă  
- Opțional: detectarea nivelului apei  

## Cerințe non-funcționale

### Performanță
- Răspuns în timp real (maxim câteva secunde)  
- Citiri stabile și precise  

### Fiabilitate
- Funcționare continuă fără erori  
- Protecție pentru pompă (fără funcționare fără apă)  

### Scalabilitate
- Posibilitatea extinderii cu mai mulți senzori/plante  

### Consum energetic
- Consum redus de energie  

### Ușurință în utilizare
- Interfață simplă pe display  
- Configurare ușoară a tipului de plantă  

### Siguranță
- Izolare electrică între pompă și microcontroller  
- Protecție la scurtcircuit și supratensiune  

### Mentenanță
- Curățare și reumplere ușoară a rezervorului  
- Componente ușor de înlocuit  

## Exemple de logică de udare

| Plantă  | Umiditate minimă | Frecvență udare |
|--------|------------------|-----------------|
| Cactus | 20–30%           | rar             |
| Aloe   | 30–40%           | moderat         |
| Flori  | 40–60%           | frecvent        |

## Posibile îmbunătățiri
- Conectare WiFi  
- Aplicație mobilă pentru monitorizare  
- Istoric al datelor  
- Alertă pentru rezervor gol  
