/*
 * Stop and Wait ARQ Simulation
 * Author: Nima_naqavi
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/internet-module.h"
#include <iostream> // baraye cout

using namespace ns3;

NS_LOG_COMPONENT_DEFINE ("Stop_and_wait_simulation");

// kelase header baraye baste ha
class SimpleHeader : public Header 
{
public:
    SimpleHeader () : seq_num (0), is_ack (0) {}
    
    void SetSeq (uint32_t s) { seq_num = s; }
    uint32_t GetSeq () const { return seq_num; }
    
    void SetIsAck (bool ack) { is_ack = ack; }
    bool CheckAck () const { return is_ack; }

    static TypeId GetTypeId (void) {
        static TypeId tid = TypeId ("ns3::SimpleHeader").SetParent<Header> ().AddConstructor<SimpleHeader> ();
        return tid;
    }
    
    virtual TypeId GetInstanceTypeId (void) const { 
        return GetTypeId (); 
    }
    
    virtual uint32_t GetSerializedSize (void) const { 
        return sizeof(seq_num) + 1; 
    }
    
    virtual void Serialize (Buffer::Iterator start) const { 
        start.WriteHtonU32 (seq_num); 
        start.WriteU8 (is_ack); 
    }
    
    virtual uint32_t Deserialize (Buffer::Iterator start) { 
        seq_num = start.ReadNtohU32 (); 
        is_ack = start.ReadU8 (); 
        return GetSerializedSize (); 
    }
    
    virtual void Print (std::ostream &os) const { 
        os << "Seq=" << seq_num << ", ACK=" << is_ack; 
    }
    
private:
    uint32_t seq_num; 
    uint8_t is_ack;
};

class MySender : public Application 
{
public:
    MySender () : running (false), base_seq (0), next_seq (0), total_pkts (10000) {}
    
    void Init (Ptr<Socket> sock, Address addr) { 
        my_socket = sock; 
        peer_addr = addr; 
    }

protected:
    virtual void StartApplication (void) { 
        running = true; 
        my_socket->Connect (peer_addr); 
        my_socket->SetRecvCallback (MakeCallback (&MySender::GetAck, this)); 
        SendBaste (); 
    }
    
    virtual void StopApplication (void) { 
        running = false; 
        if (timer_event.IsPending ()) {
            timer_event.Cancel (); 
        }
    }

private:
    void SendBaste () {
        if (!running) return;
        
        if (next_seq == base_seq && next_seq < total_pkts) {
            Ptr<Packet> p = Create<Packet> (1000); // size baste 1000 byte
            SimpleHeader hdr; 
            hdr.SetSeq (next_seq); 
            hdr.SetIsAck (false); 
            p->AddHeader (hdr);
            
            my_socket->Send (p);
            std::cout << "--> [Sender] Packet Sent: " << next_seq << std::endl;
            
            next_seq++; 
            SetTimer ();
        }
    }
    
    void SetTimer () {
        if (timer_event.IsPending ()) {
            timer_event.Cancel ();
        }
        // timeout ruye 200ms
        timer_event = Simulator::Schedule (Seconds (0.2), &MySender::TimeoutErshad, this);
    }
    
    void TimeoutErshad () {
        std::cout << "!!! [Sender] Timeout! Retransmitting: " << base_seq << std::endl;
        next_seq = base_seq; // bargasht be aghab
        SetTimer (); 
        SendBaste ();
    }
    
    void GetAck (Ptr<Socket> sock) {
        Ptr<Packet> pkt;
        while ((pkt = sock->Recv ())) {
            SimpleHeader hdr; 
            pkt->RemoveHeader (hdr);
            
            if (hdr.CheckAck ()) {
                uint32_t ack_val = hdr.GetSeq ();
                std::cout << "<-- [Sender] ACK Received for: " << ack_val << std::endl;
                
                base_seq = ack_val + 1;
                timer_event.Cancel (); 
                SendBaste ();
            }
        }
    }
    
    Ptr<Socket> my_socket; 
    Address peer_addr; 
    bool running; 
    uint32_t base_seq; 
    uint32_t next_seq; 
    uint32_t total_pkts; 
    EventId timer_event;
};

class MyReceiver : public Application 
{
public:
    MyReceiver () : expected_seq (0) {}
    
    void Init (Ptr<Socket> sock) { 
        rec_socket = sock; 
    }

protected:
    virtual void StartApplication (void) { 
        rec_socket->Listen (); 
        rec_socket->SetRecvCallback (MakeCallback (&MyReceiver::GetPacket, this)); 
    }

private:
    void GetPacket (Ptr<Socket> sock) {
        Ptr<Packet> p; 
        Address sender_addr; 
        
        while ((p = sock->RecvFrom (sender_addr))) {
            SimpleHeader hdr; 
            p->RemoveHeader (hdr);
            uint32_t sq = hdr.GetSeq ();
            
            std::cout << "--> [Receiver] Packet Received: " << sq << std::endl;
            
            if (sq == expected_seq) {
                ReplyAck (sock, sender_addr, expected_seq);
                expected_seq++;
            } 
            else if (expected_seq > 0) {
                // agar baste tekrari bud
                ReplyAck (sock, sender_addr, expected_seq - 1);
            }
        }
    }
    
    void ReplyAck (Ptr<Socket> sock, Address addr, uint32_t sq) {
        Ptr<Packet> ack_pkt = Create<Packet> (10); 
        SimpleHeader hdr; 
        hdr.SetSeq (sq); 
        hdr.SetIsAck (true); 
        ack_pkt->AddHeader (hdr);
        
        sock->SendTo (ack_pkt, 0, addr);
        std::cout << "<-- [Receiver] ACK Sent: " << sq << std::endl;
    }
    
    Ptr<Socket> rec_socket; 
    uint32_t expected_seq;
};

int main (int argc, char *argv[])
{
    double err_rate = 0.00001; 
    std::string prop_delay = "10ms";
    
    CommandLine cmd; 
    cmd.AddValue ("ber", "Bit Error Rate", err_rate); 
    cmd.AddValue ("delay", "Delay kable", prop_delay); 
    cmd.Parse (argc, argv);
    
    NodeContainer my_nodes; 
    my_nodes.Create (2);
    
    PointToPointHelper p2p_link; 
    p2p_link.SetDeviceAttribute ("DataRate", StringValue ("1Mbps")); 
    p2p_link.SetChannelAttribute ("Delay", StringValue (prop_delay));
    
    NetDeviceContainer net_devs = p2p_link.Install (my_nodes);
    
    // ezafe kardane error
    Ptr<RateErrorModel> err_model = CreateObject<RateErrorModel> (); 
    err_model->SetAttribute ("ErrorRate", DoubleValue (err_rate)); 
    err_model->SetAttribute ("ErrorUnit", StringValue ("ERROR_UNIT_BIT"));
    net_devs.Get (1)->SetAttribute ("ReceiveErrorModel", PointerValue (err_model));
    
    InternetStackHelper int_stack; 
    int_stack.Install (my_nodes);
    
    Ipv4AddressHelper ip_add; 
    ip_add.SetBase ("10.1.1.0", "255.255.255.0"); 
    Ipv4InterfaceContainer ifaces = ip_add.Assign (net_devs);
    
    // tanzimat sender
    Ptr<Socket> send_sock = Socket::CreateSocket (my_nodes.Get (0), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    Ptr<MySender> sender_app = CreateObject<MySender> (); 
    sender_app->Init (send_sock, InetSocketAddress (ifaces.GetAddress (1), 9));
    my_nodes.Get (0)->AddApplication (sender_app); 
    sender_app->SetStartTime (Seconds (1.0)); 
    sender_app->SetStopTime (Seconds (15.0));
    
    // tanzimat receiver
    Ptr<Socket> rec_sock = Socket::CreateSocket (my_nodes.Get (1), TypeId::LookupByName ("ns3::UdpSocketFactory"));
    InetSocketAddress loc_addr = InetSocketAddress (Ipv4Address::GetAny (), 9); 
    rec_sock->Bind (loc_addr);
    Ptr<MyReceiver> receiver_app = CreateObject<MyReceiver> (); 
    receiver_app->Init (rec_sock);
    my_nodes.Get (1)->AddApplication (receiver_app); 
    receiver_app->SetStartTime (Seconds (0.5)); 
    receiver_app->SetStopTime (Seconds (15.0));
    
    // payan sim
    Simulator::Stop (Seconds (16.0)); 
    Simulator::Run (); 
    Simulator::Destroy ();
    
    return 0;
}