<?xml version="1.0" encoding="UTF-8"?>
<Dataset xmlns="http://www.iho.int/S124/gml/2.0" xmlns:S100="http://www.iho.int/s100gml/5.0"
         xmlns:gml="http://www.opengis.net/gml/3.2" xmlns:xlink="http://www.w3.org/1999/xlink" gml:id="exercise1">
  <S100:DatasetIdentificationInformation>
    <S100:encodingSpecification>S-100 Part 10b</S100:encodingSpecification>
    <S100:encodingSpecificationEdition>1.0</S100:encodingSpecificationEdition>
    <S100:productIdentifier>S-124</S100:productIdentifier>
    <S100:productEdition>2.0.0</S100:productEdition>
    <S100:applicationProfile>Exercise</S100:applicationProfile>
    <S100:datasetFileIdentifier>exercise1</S100:datasetFileIdentifier>
    <S100:datasetTitle>Simulated buoy status</S100:datasetTitle>
    <S100:datasetReferenceDate>2026-06-14</S100:datasetReferenceDate>
    <S100:datasetLanguage>eng</S100:datasetLanguage>
    <S100:datasetTopicCategory>oceans</S100:datasetTopicCategory>
    <S100:datasetPurpose>base</S100:datasetPurpose>
    <S100:updateNumber>0</S100:updateNumber>
  </S100:DatasetIdentificationInformation>
  <members>
    <NavwarnPreamble gml:id="header">
      <generalArea><locationName><language>eng</language><text>A Coruña</text></locationName></generalArea>
      <messageSeriesIdentifier>
        <agencyResponsibleForProduction>ARDORA</agencyResponsibleForProduction>
        <nameOfSeries>EXERCISE</nameOfSeries>
        <warningNumber>1</warningNumber>
        <warningType code="1">Local Navigational Warning</warningType>
        <year>2026</year>
      </messageSeriesIdentifier>
      <intService>false</intService>
      <navwarnTypeGeneral code="1">Aids to Navigation Changes</navwarnTypeGeneral>
      <publicationTime>2026-06-14T08:04:00Z</publicationTime>
    </NavwarnPreamble>
    <NavwarnPart gml:id="part">
      <warningInformation>
        <information><language>eng</language><text>EXERCISE. Entrance buoy off station.</text></information>
      </warningInformation>
      <header xlink:href="#header"/>
    </NavwarnPart>
  </members>
</Dataset>
