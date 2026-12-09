import Foundation
import CoreLocation
import UIKit

final class LocationStreamer: NSObject, ObservableObject, CLLocationManagerDelegate {
    @Published var isStreaming: Bool = false {
        didSet {
            if isStreaming {
                start()
            } else {
                stop()
            }
        }
    }
    @Published var lastCoordinateText: String = "לא פעיל"
    @Published var authorizationStatus: CLAuthorizationStatus = .notDetermined

    private let manager = CLLocationManager()
    private weak var ble: BLEController?
    private var lastSentAt: Date = .distantPast

    init(ble: BLEController) {
        self.ble = ble
        super.init()
        manager.delegate = self
        manager.desiredAccuracy = kCLLocationAccuracyBest
        manager.distanceFilter = 5
        authorizationStatus = manager.authorizationStatus
        UIDevice.current.isBatteryMonitoringEnabled = true
    }

    private func start() {
        if manager.authorizationStatus == .notDetermined {
            manager.requestWhenInUseAuthorization()
        }
        manager.startUpdatingLocation()
        lastCoordinateText = "ממתין לאות GPS..."
    }

    private func stop() {
        manager.stopUpdatingLocation()
        lastCoordinateText = "לא פעיל"
    }

    func locationManagerDidChangeAuthorization(_ manager: CLLocationManager) {
        authorizationStatus = manager.authorizationStatus
        if isStreaming && (authorizationStatus == .authorizedWhenInUse || authorizationStatus == .authorizedAlways) {
            manager.startUpdatingLocation()
        }
    }

    func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        guard isStreaming, let loc = locations.last else { return }
        let now = Date()
        guard now.timeIntervalSince(lastSentAt) >= 3.0 else { return }
        lastSentAt = now

        let speedKmh = max(0, loc.speed) * 3.6
        let heading = max(0, loc.course)
        let rawBat = UIDevice.current.batteryLevel
        let batPct = rawBat >= 0 ? Int(rawBat * 100) : 100

        lastCoordinateText = String(format: "%.4f, %.4f • %.0f קמ״ש", loc.coordinate.latitude, loc.coordinate.longitude, speedKmh)
        ble?.sendPhoneTelemetry(
            lat: loc.coordinate.latitude,
            lon: loc.coordinate.longitude,
            alt: loc.altitude,
            speedKmh: speedKmh,
            heading: heading,
            battery: batPct
        )
    }

    func locationManager(_ manager: CLLocationManager, didFailWithError error: Error) {
        if isStreaming {
            lastCoordinateText = "שגיאת מיקום — בדוק הרשאות"
        }
    }
}
