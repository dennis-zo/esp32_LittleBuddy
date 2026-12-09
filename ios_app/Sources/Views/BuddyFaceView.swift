import SwiftUI

struct BuddyFaceView: View {
    let expression: BuddyExpression
    let isConnected: Bool

    @State private var pulse = false

    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius: 20, style: .continuous)
                .fill(Color(hex: 0x04070E))
                .overlay(
                    RoundedRectangle(cornerRadius: 20, style: .continuous)
                        .stroke(
                            isConnected ? expression.accentColor.opacity(0.85) : Color.hudCardBorder,
                            lineWidth: 2
                        )
                )
                .shadow(color: isConnected ? expression.accentColor.opacity(0.28) : .clear, radius: 10)

            VStack(spacing: 8) {
                eyesView
                mouthView
            }
            .scaleEffect(pulse ? 1.03 : 0.98)
            .animation(.easeInOut(duration: 1.8).repeatForever(autoreverses: true), value: pulse)
        }
        .frame(width: 96, height: 82)
        .onAppear { pulse = true }
    }

    @ViewBuilder
    private var eyesView: some View {
        let color = isConnected ? expression.accentColor : Color.gray.opacity(0.45)

        switch expression {
        case .sleeping, .sleepy:
            HStack(spacing: 18) {
                Capsule().fill(color).frame(width: 18, height: 4)
                Capsule().fill(color).frame(width: 18, height: 4)
            }
        case .happy, .tickled, .dancing:
            HStack(spacing: 16) {
                Text("^").font(.system(size: 24, weight: .black, design: .rounded)).foregroundColor(color)
                Text("^").font(.system(size: 24, weight: .black, design: .rounded)).foregroundColor(color)
            }
        case .love:
            HStack(spacing: 14) {
                Image(systemName: "heart.fill").font(.system(size: 16)).foregroundColor(color)
                Image(systemName: "heart.fill").font(.system(size: 16)).foregroundColor(color)
            }
        case .dizzy:
            HStack(spacing: 16) {
                Text("×").font(.system(size: 22, weight: .black, design: .rounded)).foregroundColor(color)
                Text("×").font(.system(size: 22, weight: .black, design: .rounded)).foregroundColor(color)
            }
        case .grumpy:
            HStack(spacing: 16) {
                RoundedRectangle(cornerRadius: 3).fill(color).frame(width: 16, height: 10).rotationEffect(.degrees(16))
                RoundedRectangle(cornerRadius: 3).fill(color).frame(width: 16, height: 10).rotationEffect(.degrees(-16))
            }
        case .surprised:
            HStack(spacing: 18) {
                Circle().fill(color).frame(width: 16, height: 16)
                Circle().fill(color).frame(width: 16, height: 16)
            }
        default:
            HStack(spacing: 18) {
                RoundedRectangle(cornerRadius: 5).fill(color).frame(width: 15, height: 18)
                RoundedRectangle(cornerRadius: 5).fill(color).frame(width: 15, height: 18)
            }
        }
    }

    @ViewBuilder
    private var mouthView: some View {
        let color = isConnected ? expression.accentColor : Color.gray.opacity(0.45)

        switch expression {
        case .sleeping:
            Text("zZ").font(.system(size: 11, weight: .bold, design: .monospaced)).foregroundColor(color.opacity(0.8))
        case .surprised:
            Circle().stroke(color, lineWidth: 2.5).frame(width: 10, height: 10)
        case .dancing:
            Text("♪ ♫").font(.system(size: 13, weight: .black)).foregroundColor(color)
        case .happy, .love, .tickled:
            Capsule().fill(color).frame(width: 20, height: 5)
        case .grumpy, .sad:
            Capsule().fill(color.opacity(0.8)).frame(width: 14, height: 3)
        default:
            Capsule().fill(color.opacity(0.75)).frame(width: 12, height: 3)
        }
    }
}
